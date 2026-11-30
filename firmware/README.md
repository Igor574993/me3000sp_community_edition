# ME3000SP ARM.bin – matching decompilation

> This document describes the byte-matching work up to release 1.0 (tag `v1.0`). From 1.1 the
> source is no longer kept byte-identical with Sofar's image; check out `v1.0` to repeat it.
> The folders `wip\` (functions not matched yet), `build\` and the Ghidra project
> `ghidra_project\` mentioned below are local working folders and are not in git; at 1.0 no
> function was left in `wip\`.

Target: `..\reference\firmware_V360\ES3000firmware\ARM.bin` (V360, 354,508 bytes,
SHA-256 `6AE23C9E…448D130E`). NXP LPC17xx (Cortex-M3), linked at **0x18000** behind a bootloader.

More fimwares can be found here: https://drive.google.com/drive/folders/1-AcNeoWvFcYnqnImUBnOYreo2CHbupfR

## Toolchain (calibrated)
| | |
|---|---|
| Compiler | ARM Compiler 5.06 update 7 (build 960), `C:\Tools\ARM_Compiler_5.06u7\bin\armcc.exe` |
| Flags | `--cpu=Cortex-M3 -O0 --c99 --split_sections --apcs=interwork -D__MICROLIB` |
| Licence | Keil MDK-Lite (`ARM_PRODUCT_PATH=C:\Tools\Keil_v5\ARM\sw\mappings`, `ARM_TOOL_VARIANT=mdk_lite`) |
| Analysis | Ghidra 12.2 headless, project `ghidra_project\`, scripts `scripts\` |

`-O0` is verified on NXP driver code and on Sofar application code; every other level differs.

## Tools (`tools\`, Python standard library)
Python 3 (standard library only): `t.cmd` / `tb` use `python` from PATH, or the interpreter named by
`ME3K_PYTHON` in `local.cmd` / `local.sh` next to them (machine-specific, not in git).
**Use these instead of ad-hoc PowerShell / `python -c` / throwaway generator scripts.**

| Tool | Use it for |
|---|---|
| `dis.py <fn\|0xaddr> [...]` | Read an original function: annotated asm (pool words -> `&symbol` / `"string"` / `LPC_CAN2` / constant, `bl` -> callee name, branch targets `>` and `-> +off`), then a pool + calls summary (= the externs the C file needs). Start every function here. |
| `offsets.py <sym\|0xaddr> [--span N]` | Struct layout of a global, firmware-wide: every offset accessed, width, R/W counts, bit-field ops, array indexing, address passed to calls, and which functions use it. |
| `table.py <addr\|sym[+off]> "<f:fmt> ..." [-n N]` / `--hex N` | Dump const data as typed rows (struct chars B H I b h i, `Ns` raw bytes, `T` 10-language text table, `S` string pointer); pointers print as `&symbol+off`. RAM addresses read the **initial values** (scatter-load data, decompressed by `me3k.ram_init`). E.g. `table.py g_bmsCanPollCfg "frames:I count:B fmt:B tmo:H" -n 7`. |
| `strings.py [REGEX] [-i] [--noref]` | Printable strings with the functions that reference them (literal pools, `xrefs.tsv`) or contain them (ADR strings). |
| `wordrefs.py <value\|lo-hi> ...` | Functions whose literal pools hold a value / address range (peripherals, globals): e.g. who uses `LPC_SSP0`. |
| `libmatch.py <file.c> <lo-hi> [--tsv out]` | Compile library source and find each function in a firmware range (relocations masked): EXACT / score; `--tsv` writes names for set_symbols. Mark library files with `verify: unlinked-ok` so verify lists functions the linker dropped as UNLINKED. |
| `verify.py ["app/x*"]` | The proof: MATCH / MISMATCH per function. |
| `compare.py <file.c> <fn> --diff [N]` | Only the differing instructions with N lines of context (without `--diff`: full side by side). |
| `shape.py <file.c> <fn>` | Mnemonic-level diff: inserted / missing instructions once the layout shifts. |
| `snip.py -e "<C>" \| <file.c> [--vs fn+0xOFF:N]` | Compile a few-line experiment and print compact code, optionally next to N original instructions. Accepts `@{ }` templates (one line per combination). The fastest way to solve a register-choice puzzle. |
| `vgen.py <template.c> <fn>` | Variant search: mark choice points in a copy of the source with `@{ A @\| B @}` (`@{#name ...@}` = linked sites), it generates every combination, scores them all in parallel and prints the best with their choices. Replaces hand-written generator scripts. |
| `variants.py <folder> <fn>` | Score a folder of ready-made candidate .c files. |
| `rename_unk.py config\<list>.txt [--dry]` | Bulk rename (lines `old new comment`): updates `symbols.txt`, the sources and the docs, and adds the original address as a comment at `extern` declarations. Used to name the former `g_unk_` / `k_unk_` / `FUN_` symbols. |
| `set_symbols.py config\names_x.tsv [--fix]` | Merge names into `symbols.txt`; lists (or with `--fix` rewrites) src/wip lines still using old names. |
| `ghidra_sync.py` | Push `symbols.txt` into Ghidra and re-export all of `out\` (finds JDK 25 itself). |
| `menumap.py [--fn F] [--strings] [--by-handler] [--tree SCREEN] [--new-handlers tsv]` | Stores of handler pointers into `g_menu` (`entry[idx].ok/back/up/down/text = fn`), firmware-wide: the menu screens, their line texts, the screen tree (follows OK handlers and the password gate), and handler entry points Ghidra has no function for. See docs\menu.md. |
| `callargs.py <fn> [--names a,b,c] [--sort a1] [--tsv f]` | Arguments of every call to a function (constants, symbols, `[g_x]` loads), firmware-wide. E.g. `callargs.py Eeprom_Write --names buf,ee,len --sort ee`. |
| `eemap.py [--md f] [--tsv f]` | EEPROM map: each address with length, RAM buffer, load/save functions and the UI texts near the saver (callers + menu screens). Regenerate `docs\eeprom_map.md` after naming. |
| `settings.py [--md f]` | Every menu editor that uses `g_numEdit`: title, min/max/decimals/unit, initial value global, apply function, what it stores and which EEPROM slots it saves. Regenerate `docs\settings_map.md` after naming. |
| `asmgrep.py "<re1>; <re2>; ..." [--src]` | Find an instruction sequence in the original firmware; `--src` only in functions already in src/ (find a matched example of a code shape). |
| `swsim.py dis.txt FUNCADDR REG LO HI [END [START]]` | Simulate a `switch` dispatch from a saved `dis` listing (REG = register with the value at entry, END = offset of the common end label, START = offset where the dispatch begins): prints body offset -> case values. |
| `csvgen.py dis.txt B L S` | Turn a char-by-char CSV writer listing (`buf[len] = c; len++;`) into C `APPEND(...)` lines. |
| `calls.py`, `callchain.py` | Callers / callees / address ranges; call chains up to a task or IRQ. |
| `todo.py [--stats] [--sort addr] [--range lo-hi] [-n N]` | Functions still open (reads build\verify_report.txt; MATCH, NEAR, SAME, LIB, INSIDE count as done). Only knows Ghidra functions: code Ghidra never made a function is missing from it. |
| `autosym.py` | Adds every `g_unk_XXXXXXXX` / `k_unk_XXXXX` name used in src/wip to symbols.txt: just use such names for new globals / flash constants, then run it. |
| `clonegen.py [--max-size N] [--families]` | Finds open functions whose code equals a matched one modulo symbols / callees and appends renamed copies to that function's file (runs a full verify first). Run after every batch. |
| `simplegen.py`, `calls2c.py fn +A:+B` | Generate trivial store+call handlers; print constant-argument call runs as C. |
| `armlib.py --range lo-hi --record` | Finds ARM C library sections (c_w / fz_ws objects) in the image and records them in `config\libfuncs.tsv`; verify counts them as `LIB`. |
| `strexpand.py tpl.c out.c`, `autotestgen.py DIR` | `@S"text"` template lines -> one `APPEND(c);` per char (char-by-char CSV writers); generator for the five sibling auto-test report writers. |
| `regmap.py <file.c> <fn>` | Proof for NEAR functions (see "Not 1:1 but proven equivalent"). |
| `equiv.py <file.c> <fn>` | Differential test for SAME functions (see "No bin match, same effect"). Run it on any parked function before believing "only registers differ". |
| `promote_near.py ... [--same]` | Move a wip function to src with its NEAR / SAME status comment. |
| `gaps.py [--min N] [--code]` | Image bytes not covered by a verified function, with the number of bytes Ghidra disassembled in each gap: finds code that never became a function (todo.py cannot see it). |

Tool cautions:
- `set_symbols.py` treats a second name at an existing address as a **rename**: never add aliases.
- clonegen clones and promoted functions live inside other src files: never rewrite a src file
  wholesale; edit or append (git is there to recover: commit first).
- verify.py also assembles `src/**/*.s` (uC/OS port, startup) and writes `INSIDE` lines for Ghidra
  entries inside a matched function.
- PowerShell: variables do not survive between tool calls (never write a file from a variable set
  in an earlier call); `[IO.File]` methods need absolute paths (`"$PWD\..."`); 5.1 strips embedded
  double quotes from native-exe arguments, so put C snippets / patches in a scratch file.
- Long jobs (full verify, equiv) one at a time: they share objects in `build\obj`.

### Keeping tool output small (token cost)
- Run tools as `.\t <tool> args` from `firmware\` (t.cmd: no long python path, stderr merged by cmd, so
  no PowerShell NativeCommandError blocks). Don't pipe python through `2>&1` in PowerShell.
- `verify` prints only mismatches + the total (`-v` for every line; full report in
  build\verify_report.txt).
- `dis --summary` (pool + calls), `dis --grep RE`, `dis --range +A:+B`: read only what you need.
- `snip` with a template and `--vs` prints the best 5 variants by instruction agreement
  (`--best N`).
- `menumap --fn F`, `callargs ... | Select-String <caller>`, `eemap` / `settings` into `--md`
  files instead of the terminal.

## Workflow
1. Pick a function (`calls.py range`, `out\functions.csv`).
2. `dis.py <fn>`; for each global it touches that is not laid out yet, `offsets.py <global>`.
3. Write it as C under `src\` (`src\nxp\` for NXP driver library code, `src\app\` for Sofar code).
   Add a name for it (step 6).
4. `verify.py "app/<file>"`. A function is MATCH only when all non-relocated bytes are identical,
   every call goes to the address `symbols.txt` gives the callee, every pointer word equals its
   symbol, and it fits its slot.
5. Not matching: `compare.py <file> <fn> --diff` and `shape.py`. For a register or instruction
   choice, reproduce the statement with `snip.py --vs`, find the shape, put it back, then let
   `vgen.py` search the remaining choices (types, statement forms, declaration order) over the
   whole function. Move the winner into `src\` and re-run `verify.py` (also the full run).
6. Names: put rows in a `config\names_*.tsv`, run `set_symbols.py <tsv> --fix`, then
   `ghidra_sync.py`, then the full `verify.py`.
7. **Git**: commit after
   every verified batch and before bulk edits (set_symbols --fix, clonegen, promotions).

## Not 1:1 but proven equivalent: `NOT 1:1` comment (NEAR)
User rule: keep aiming for 1:1; when that proves impossible and the code differs only trivially,
the function goes to `src\` under its normal name with a `/* NOT 1:1 (<name>): ... */` comment
directly above its definition saying what differs. That comment is the status verify.py reads
(names carry no prefix since 2026-11-29, user request). It must be certain not to change behaviour on the device, so promotion needs:
- the same size as the original slot (no address in the image moves) and every relocation correct;
- `tools\regmap.py <file.c> <fn>` = **PROVEN**: translation validation of the whole function. Both
  sides are disassembled by fromelf (the original bytes are assembled with `DCI` at the compiled
  layout); the CFGs are walked in lockstep with a register correspondence (identity on entry).
  Every instruction must be the same operation with the same immediates / offsets / branch targets
  / pool slots, every register read must correspond (so stores, flags and call arguments are the
  same values), calls need their argument registers identity-mapped (argument count from the
  callee's C definition, the AEABI table, or inferred from the callee's original code), returns
  need r0 (non-void) and r4-r11 identity; joins intersect to a fixpoint. TBB/TBH tables (bounded
  by the CMP/BCS before them, byte-identical), writeback loads/stores, `ldr pc,[sp],#n` returns
  and adjacent independent swapped instructions are modelled; anything else fails.
- `verify.py` reruns regmap for every `NOT 1:1` function and reports `NEAR` only when it
  is PROVEN (the summary line counts them separately; todo.py counts NEAR as done).
- `tools\promote_near.py wip\x.c src\app\x.c Fn 0xADDR "what differs" [--append]` does the move
  (refuses to overwrite an existing src file without `--append`, refuses an address that is
  already MATCH); the name does not change, so no set_symbols step is needed.
- `tools\nearsurvey.py wip\x.c Fn...` surveys wip functions (appends "from src/X.c" fragments to
  their host as `wip\_near_x.c`). `deadregs.py` / `nearcheck.py` are older local checks.
Typical NEAR differences: the `bic r1`/`strb r1` bit-clear shape, constant stores through r0 vs r1,
consistently swapped callee-saved registers, a scratch register for a constant, the digit-store
permutation of the energy CSV writers. A different size, an extra/missing instruction (uxtb),
different signedness (asr vs lsr) or a different branch layout are NOT trivial: they stay in wip.

## No bin match, same effect: `NO BIN MATCH, SAME EFFECT` comment (SAME)
User rule (session 9): when 1:1 is not reachable in reasonable time and the function is not NEAR
either (other instructions, another size), check that the code does the same thing in practice
and move it to `src\` under its normal name with a `/* NO BIN MATCH, SAME EFFECT (<name>): ... */`
comment directly above its definition saying what differs (the comment is the status).
- `tools\equiv.py <file.c> <fn>` is the check: a differential test, not a proof. The original
  bytes and the compiled code (relocated to free flash) run in the emulator's Cortex-M3
  interpreter (`..\emulator\emu\cpu.py`) on the same inputs. Compared: every call leaving the
  function (target, argument registers by callee arity, stack words of variadic callees, data
  behind pointers into the own frame or the own literal area), `svc` numbers, the state of all
  non-stack memory at each call and at return, the ordered peripheral accesses, the return value,
  r4-r11 and sp. Callees are stubs with input-controlled results that also write one
  input-controlled byte behind every argument pointing into the caller's frame (u8 *err).
  Options (per function in `config\equiv_opts.tsv`): `--real f,g` runs named callees as firmware
  code (needed when the original relies on what a callee leaves in r1-r3, as UART_SetupCbs does
  with getUartNum); `--budget N` limits the steps of one run (task loops that never return);
  `--arity f=N` gives the argument count of a callee that is not in src yet.
  A coverage-guided fuzzer (constants of the code, compare operands -> inputs) drives the inputs;
  the result line gives the instruction coverage reached.
- A `DIFFERENT` result is a real source error until shown otherwise: it found the two mistakes
  in the auto-test CSV writer (signed `/ 16` and an `if` over half of the two-statement APPEND
  macro), after which all six writers matched 1:1.
- Guardrails (a run once took 20 GB): per-run limits on steps, calls, peripheral accesses and
  bytes written, a wall clock (`--time`, default 180 s; `--stale N` stops after N runs without a
  new path) and a hard 1.5 GB process memory limit (Windows job object -> MemoryError).
- `verify.py` runs equiv for every such function and reports `SAME` when there is no difference
  and coverage is >= 90 % (`SAME_MIN_COVERAGE`); results are cached in `config\equiv_cache.json`
  by a hash of the compiled code, so only changed functions are retested. todo.py counts SAME as
  done. Promote with `tools\promote_near.py ... --same`.
- These functions may be larger or smaller than the original slot: a linked image built from them
  would move addresses. Timing-relevant code (the busy delay 0x1D0CE) was checked by hand to run
  the same instructions per loop iteration.

## Rules learned so far
- RAM globals are declared `extern` and given addresses in `symbols.txt` (`<addr> <name> data`).
- One literal-pool base + byte offsets in the firmware = a **struct**, not separate variables
  (armcc -O0 does not merge separate globals).
- NXP driver code is library **v2.x** (2010) built with `DEBUG`; reproduce assert lines with
  `#line N "LPC17xx\\lpc17xx_xxx.c"`. Headers in `include\nxp\` are from v3.1 (same API).
- String literals sit inside the function's own section (after its literal pool).
- Register assignment is sensitive to statement shape: e.g. Modbus_CRC16 only matches with a
  separate `uIndex &= 0xFF;` statement (it emits the UXTB *and* moves hi/lo/len to r3/r4/r5).
- **File boundaries matter**: if a callee is defined in the same .c file, armcc knows its stack
  needs and may drop the 8-byte-alignment pad register in the caller. Modbus_CrcMismatch only
  matches (push {r4-r8,lr}) when Modbus_CRC16 is in another file. Use this to infer the
  original module boundaries.
- Bit-field writes: `g.f = x` reloads the base literal for the store (`ldrb r0,[r0]` ... `ldr r1,=g`
  / `strb r0,[r1]`). A store that **keeps the base** (`ldrb r2,[r0,#o]; bfi r2,..; strb r2,[r0,#o]`)
  comes from a block-local pointer: `{ uint8_t v = x; { T *p = &g; p->f = v; } }` (BmsCan_RxPylon).
- Shift forms differ: with a local, `w >> n` gives ASRS while `(w & m) >> n` and
  `(unsigned int)w >> n` give LSRS. The forms also change the r0/r1 choice of later statements.
- Isolate a register-choice puzzle in a few-line snippet first (`snip.py`), then plug the winning
  shape back into the full function and let `vgen.py` search the rest.
- The first access to each struct member can change register order (BmsCan_OnRx: a test frame
  read as `dataA[]`/`dataB[]` mismatches, one `data[8]` array matches).
- `if (bad) { x = 1; break; }` jumps straight to the switch end. `if .. else` jumps to the
  `break` after the else, so a branch target that points at the end of the switch tells them apart.
- **Same-file callee knowledge is transitive and goes further than the pad**: if every function
  in a call tree is in the file, armcc drops the 8-byte pad *and* keeps values in caller-saved
  registers across calls it knows leave them alone (LCD_WriteCmd: `push {lr}; mov r3,r0` because
  LCD_BusWrite only uses r0-r2). Linked addresses do not follow files: lcd.c is spread over
  0x4B20C, 0x506FC and 0x5426C... Source order inside the file did not matter.
- An argument stored to a stack slot and then passed straight in r0 (`str r0,[sp]; bl`) comes
  from a plain expression argument with register pressure, not from a `tmp` variable (that one
  reloads it: `str; ldr; bl`) (LCD_PutChar).
- Switch case **order in the source** shows in the TBB table: the code blocks are emitted in source
  order, so read the table to get the order back (LCD_Put3: cases 2,3,0,1,6,7,4,5).
- `u8 >> n` gives ASRS; `(u8 & mask) >> n` gives LSRS (LCD_Put8, LCD_Put3x2).
- `do { ... } while (0)` (macro bodies) compiles to a `nop` before the block (and one at the
  join after an `if` inside it): a lone `nop` around a statement group means a macro. The menu
  navigation macros are in `include\menu.h` (NAV_PUSH_SEL / NAV_POP_SEL / ...).
- Chained assignment `a = b = x;` stores `b` first: two stores of one register in the "wrong"
  order (`str [+4]` then `str [+0]`) are `.ok = .back = x`.
- `cond ? A : B` emits A first when the branch skips on the *negated* test: an original that
  computes the expression after a `beq` and falls through to the constant is `x != y ? 9 : expr`.
- A frame that is not 8-byte aligned (odd register count with no pad, e.g. `push {r3-r10,lr}` with
  r3 as local space) means armcc knew every callee's needs: the callees were in the same file.
  This proved that the menu helpers and the LCD driver (incl. LCD_DrawText) are one source file:
  `src\app\lcd.c` holds them together (addresses 0x254B4, 0x2762C.., 0x2B410, 0x4B20C, 0x506FC,
  0x5426C..). When a function only mismatches by such a pad, put it next to its callees.
- The return type of a callee shows in the caller: `col = f()` without `uxtb`/`and #0xff` means
  f returns u8 (LCD_DrawText).
- armcc -O0 knows a register's value after `cmp rX,#k; bne`: `if (v == 1) s.f = 1;` stores the
  compared register (`strb r0`), with no `movs` (Pcc_ApplyDeviceType).
- Locals get registers in **declaration** order but are initialised in **statement** order:
  `movs r6,#10; movs r5,#3` is `u8 row, col; col = 10; row = 3;` (Bat_ApplyCapacity).
- Flag bytes read with `ubfx` but set with `orr`/`bic` are a union of a byte and bit-fields:
  reads `x.bit.f`, writes `x.byte |= 0x10` (a bit-field `= 1` gives `bic`+`adds`) (g_pccCfg).
- An epilogue (`pop`) right after the first test, with the function's end doing `nop; b` back
  to it, is an early `if (!x) return;` (Screen_Home). `if (x) { body }` puts the pop at the end.
- `__svc(0)` calls: `void __svc(0) OS_Svc(int op);` gives `movs r0,#op; svc 0` (op 2 = enter
  critical, 3 = exit).
- `memset(p, 0, 7)` is inlined at -O0 (`str; strh; strb`). How the base register is carried
  from one cleared record to the next depends on the record type: separate struct members of a
  7-byte struct type match, `u8 x[4][7]` rows do not (Pcc_SaveAll).
- A long function that touches one global through many fields keeps the literal of the first
  address it takes (`&g+0x50`) and reaches the others with `subs`/`adds`: write plain field
  accesses and the compiler reproduces it (Pcc_LoadAll, 2.2 KB, matched as written).
- Session 6 rules:
  - Locals: function-level declaration order is the register order (r4, r5, ...); a block-local
    (`case 8: { u8 i; ... }`) gets its register last.
  - Call arguments are evaluated right to left; `v / p, v % p` as two arguments share one load.
  - `if (x) { ...; return; } rest;` puts the epilogue after the first block; the function then
    ends with `nop; b epilogue`. `if (ok) f(); else return 1; return 0;` puts `return 1` first.
  - A `case` that falls through into the next one leaves a `nop`.
  - `u16 x; x >> 8` gives ASRS; an int gives LSRS when only the low byte is stored.
  - `(int8_t)e` keeps its sxtb only when stored through a signed type.
  - `((v >> 8) & 0xF0) >> 4` gives `asrs #8; lsrs #4`.
  - A u8 local whose address is taken is stored with a word `str` into its slot.
  - `va_list ap;` is declared before the buffer.
  - Text tables: one literal + adds/subs means one `[][10]` array; separate pool words per row
    mean separate symbols.
  - Static helpers the compiler knows preserve registers (getUartNum) are defined in the same
    file, before their callers, even when the linker places them elsewhere.
  - NXP driver code (UART, WDT): copy the v2.x source verbatim with `#line` for CHECK_PARAM; the
    v3 header's PARAM_WDT_CLK_OPT is wrong (redefine it).
- Session 7 rules:
  - `10 * v + x` gives `movs r5,#10; mla`; `v * 10` gives shift-add.
  - `memcpy(buf, "literal", sizeof buf)` gives `adr` + `__aeabi_memcpy4` (literal in the code
    section); `char buf[N] = "literal"` copies from the file's `.constdata` (verify needs a
    `0xADDR app/file.c:.constdata data` line in symbols.txt).
  - `while (1);` is `nop; b .` (Ghidra splits it into two entries).
  - A function ending in an infinite loop gets no push (tasks), a call to a
    `__declspec(noreturn)` function gets no frame (NMI_Handler).
  - `case X: ...; break;` inside an if/else chain: an explicit `break` jumps straight to the
    switch end, the else-chain end goes through an extra `b`.
  - A lone `nop` before a `for` can be `__nop()` or a self-assignment (`n = n;`).
  - `while (f() == 1) break;` gives `b body; b exit; body: ...; beq` (Xm_FlushInput).
  - Unaligned 4/6/7-byte `memcpy` with a constant length is inlined as ldr/ldrh/ldrb.
  - armlib: the C library, fplib and `__ARM_fpclassify` are matched as library sections
    (tools/armlib.py), not written as C.
- `g_menuSel` is `volatile` (include/menu.h): `a[g_menuSel]++` then computes the element
  address once (`adds r0,r1,r2; ldrb; adds; strb`); non-volatile re-reads the index.
- Menu texts referenced through the literal pool are separate `const char k_...[]` objects
  (unaligned, consecutive in flash); a string literal in the call would be placed after the
  function (adr), so check the pool word first.
- Order of `case` blocks in the source = order of the code (the tbb table shows it; read the
  table bytes, the compare view prints them as words).
- `a[6 + i] = x` computes the index first (`ldr i; adds #6; ldr =a`), `a[i + 6]` loads the base
  first. `2 * n + 2` gives `lsls; adds`, `n * 2 + 2` gives `movs #2; add r,r,n,lsl #1`.
- A bit toggle is `x = !x` (lsrs + mvns + bfi); `x = ~x` gives `mvn.w ..,lsr`.
- Locals in memory: the first declared local gets the highest stack address. A local that is
  stored and immediately reloaded (`str r0,[sp,#n]; ldr r0,[sp,#n]`) is `volatile`.
- A pool literal for a plain constant (`ldr r0,=0x18000`) is an address expression: here
  `SCB->VTOR = (uint32_t)__Vectors` (symbol at 0x18000).
- A `push {lr}` frame (no pad register) means the callee is in the same file (see above).
- `ldrh; sxth; strh` = a value converted to int16 *and stored into an int16 object*
  (`((int16_t *)g_mbInfoRegs)[0x37] = (int16_t)x`); into a u16 object armcc drops the sxth.
- `tx[n] = m >> 8` from a halfword in memory: `ldrh; asrs` = the member is **u16**,
  `ldrh; ubfx #8,#8` = the member is **int16** (the u8 store drops the sign; Sofar_Fn63_Record).
- An unaligned frame (`push {r0-r3}; push {r4-r7,lr}` = 9 words) is the "callee in the same
  file" rule again: BmsCan_RxType3 lives in bms_limits.c with Bms_SetCurrentLimits.
- CAN message bytes: `ldrb.w r0,[sp,#off]` = `m.d0[0]` (index 0 / plain member), `add r0,sp,#base;
  ldrb r0,[r0,#k]` = a non-zero array index (`m.d0[1]`, even `m.d0[4]` past the end).
- 1-bit fields from a byte: `bf = (x & 0x20) >> 5` keeps the value in r0 (`lsrs r0` then
  `ldr r1,=g`); `bf = x >> 5` puts it in r1.
- `beq body; b far` with the body's last branch going back to that `b` = `if (!cond) break;`
  then the body (not `if (cond) {...} break;`). A switch default that goes straight to the
  epilogue = `default: return;`.
- A function without calls may keep a local in r0..r3 (`movs r0,#0` at entry = `u8 x = 0;`).
- A very large function (4 KB, 0x4B8D8) can get every local spilled to the stack (`push {lr}`
  only, full-word ldr/str of u8 locals); 5.06u7 does the same for the same source.
- `x >= K - y` where the original loads x into r1 and computes `rsb.w r0,r0,#K` before `cmp r1,r0`:
  write `x >= -y + K` (the plain form puts x in r0; EnergyMode_0). `x >= y + K` needs no change.
- `b[1] = v >> 8` of a u16 local: `lsrs` = `(unsigned)v >> 8`, `asr` = plain `v >> 8`.
- A run of equal-constant stores `movs r1,#c; ldr r0,=g; str r1,[r0,#a]; str r1,[r0,#b]..` after
  a first `movs r0,#c; ldr r1,=g; str r0,[r1]` = consecutive elements of an **array member** of a
  struct (EnergyStats_ResetBlk1 `v[0..6] = 0`; TOU slot `days[7] = 1`). Plain scalar members
  keep the value in r0.
- `switch` on a register number with many cases: decode the case -> body mapping by simulating
  the compare tree / tbb / tbh (`swsim.py`), then write the cases
  in body (code) order; empty `case X: break;` give the separate `b end` islands.
- An array read with ldrb for some elements and ldrsb for others is an int8_t array with
  `(u8)` casts on the unsigned reads (g_touEditDigits).
- Open: some globals (`g_stateFlags`, `g_invStatus`) clear bits as `ldrb r0; bic r1,r0;
  ldr r0,=g; strb r1` in the menu code but with the usual r0 shape in task09.c; not reproduced
  (functions with only this difference are NEAR / SAME; `asmgrep` finds the shape).
- Task loops: `while (1)` compiles to a jump to the loop end first (`b end` ... `end: b top`),
  `for (;;)` does not (Task11). Tasks start with `pdata = pdata;` (a `nop`).
- Library code: compile the reference source and let `tools\libmatch.py` place it (FatFs R0.13a:
  48 of 59 exact in the first run). Then fix the configuration from the near misses (compare
  constants such as `cmp #0x7f` for FF_MAX_LFN).
- Stack locals: the first one declared gets the **higher** sp offset (BmsCan_Poll: `uint8_t err;`
  declared before the 8-byte struct `cfg` gives err at sp+8, cfg at sp+0).
- A ternary assignment `x = c ? a : b;` and `if (c) x = a; else x = b;` allocate registers
  differently (CLKPWR_SetPCLKDiv matches only with if/else, even though NXP's source uses the ternary).
- Not every NXP function is next to its file's other functions: `can_SetBaudrate` (static in NXP)
  is at 0x50990, far from the rest of lpc17xx_can.c. Look up the CHECK_PARAM line to identify it.
- `do { ... } while (0)` emits a `nop` at the block start and one at its end (the `break`
  target). A body that starts with `nop` and has the `return` inside the block is
  `do { ...; return v; } while (0);` (I2C driver). Locals declared *inside* that block get
  registers after the parameters (i2c write byte: `do { int mask = 0x80, d = b; ...`).
- `if (f(a) == 0 && f(b) == 0 && f(c) == 0) { ... }` gives direct `cbnz r0,else` per test;
  `if (f(a)) goto fail;` gives `cbz next; b fail` (EEPROM page write).
- CMSIS 5 NVIC helpers are inlined even at -O0; `__COMPILER_BARRIER()` = `__schedule_barrier()`
  = a `nop` pair around the ISER store (`__NVIC_EnableIRQ`); DisableIRQ has `dsb; isb`.
- Many LCD texts are not literals in the function: the pool points into a shared string area
  (0x59xxx..0x63xxx). Declare them `extern const char k_unk_XXXXX[];`.
- `x >> 4` of a u8 global gives ASRS; LSRS comes from `(x & 0xF0) >> 4` (folded) or `(unsigned)x >> 4`.
- `v = v * 10` with a u16 local stored as a word (`str`) and read with `ldrh`: stack u16 locals
  are stored with `str` (address-taken `u16 v` passed to BinToBcd16).
- `a <<= 8` on a u16 local gives `and.w r, 0xFFFF, r, lsl #8`; `(p[0] << 8) | p[1]` loads p[1] first.
- A local holding the result, declared first, keeps r0 free: `int r; ... r = x << 3; return r;`.
- When the decompile does not match, generate candidate variants (see tools/variants.py) rather
  than hand-tweaking: types, declaration order, statement splitting, operand order.

- Session 7-9 rules:
  - Block-local declarations (`else { u8 sum = 0; ... }`) put short-lived values in r1/r2 and
    change the branch layout (FrameCheck).
  - A store of a constant right before `return` uses r1 unless the function returns that value
    (`return g = 0;`) or falls off the end of a non-void function (several originals do:
    Rtc_ReadClock, NVIC_SetPriorityEnable).
  - `4 * i + K` gives lsls+addw, `i * 4 + K` gives movw+add.
  - A struct parameter that starts in r1..r3 and spills makes the `push {r0-r3}` /
    `ldr pc,[sp],#0x14` frame (Ratio_Calc: one 24-byte struct).
  - armcc replaces a redundant `bad = 0` with a nop. Out-of-range 16-bit branches go through a
    nearby `b` (branch island): those shapes follow from code size, not from a source construct.
  - A lone extra nop after an if/else = `switch` with `default:`; a missing island branch = no
    `default:`. A u8 vs u16 parameter in the callee prototype decides the uxtb at the call.
  - Char-by-char writers are plain `buf[len] = c; len++;` (two statements, so a conditional one
    needs braces: `if (x) { APPEND(c); }`); BCD high digit with lsr is
    `'0' + ((unsigned)b >> 4)`, `b / 16` and `b >> 4` give asr.
  - A caller without narrowing after a call whose callee has no uxtb either: the two files
    disagree on the prototype (Eeprom_VerifyWrite returns int in eeprom_verify.c, Eeprom_Write declares
    it u8); keep them in separate files.
  - A value spilled to the stack although r10 is free, loaded before a call and returned after
    it: needs a `volatile` local plus a separate result variable (Eeprom_VerifyWrite; still 2 swapped
    instructions).
- Session 10 rules:
  - Scalars that live on the stack although registers look free (`str r0,[sp,#n]` then a reload
    for every use) while a parameter sits in r11: declare those locals `volatile`; the remaining
    locals then take r4.. in declaration order and the parameter the next register (0x4F274,
    matched 1:1 this way; also `tmo` / `tmp` in the DSP link exchange).
  - The alignment of a struct decides how its 7-byte members are copied / passed by value
    (two word loads for a word-aligned member, ldr+ldrh+ldrb otherwise) and whether a 12-byte
    copy keeps dst in r0: declare the complete struct, including a later u32 member
    (g_pccCfg has `u32 writes` at +0x4C).
  - A `b` to the very next block right after a then-block that already ends in a `b` is a branch
    island for a cbz / cbnz (range 126 bytes, decided before the code shrank), not an `else`:
    write the plain `a && b && c && d` condition (Pcc_Process). Conditional branches chain
    through such islands too (`bge X` where X is another `bge`).
  - `if (c) { ... } else return;` gives `...; b over; b epilogue; over:`.
  - A variable declared at the start of each block that uses it (`u32 t = f();`) gets its
    register after all function-level locals; one function-level declaration does not.
  - `u8 i = 0;` followed by `for (i = 0; ...)`: the second initialisation becomes a nop.
  - `a[4 + i] = v` computes the index before the base load, `a[i + 4]` after it.
  - Separate pool words for `&tab+0x28` and `&tab+0x50` mean separate symbols (rows of a text
    table declared one by one), one word + `adds` means indexing one 2D array.
  - A halfword global whose high byte is taken with lsrs is read as `(unsigned)x >> 8`, with
    ubfx #8,#8 it is an int16 object, with asrs a plain u16.
  - if-tree functions with hundreds of leaves (0x58018) and stage machines (0x41B9C) are faster
    to regenerate from the listing with a one-off script than to type; let the script print the
    C and compare.
- Unproven hypothesis for the remaining register puzzles (bic-r1 clear, r0/r1 phase of constant
  stores, `push {lr}` wrappers of the delay loop, UART_SetupCbs keeping r2/r3 across a call):
  those objects may come from another armcc build (Keil rebuilds only changed files). Only
  5.06u7 is installed; testing needs another 5.0x build.
- Firmware slips, kept as found: several default / loader functions save with the wrong save
  function (Bms26_Load, Cmd104Value_Default, QvTime_Default, Ee_Default13A0).

## Limits
MDK-Lite cannot link images over 32 KB, and its objects are in an Arm-only wrapped format, so
this project verifies **per function** and does not produce a relinked ARM.bin. Relinking the
whole image needs an MDK licence without the size limit (then use armlink + a scatter file).

## Community Edition version
The free-toolchain (GCC) image shows "ME3000SP Community Edition", the version and the build date on the boot screen. The version number is in `gcc/version.h` (`ME3K_CE_VERSION`); details in `gcc/README.md`, section "Version".
