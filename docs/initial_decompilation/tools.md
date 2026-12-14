# Tools of the initial decompilation

The tools in `firmware/tools/initial_decompilation` were written to recover the source from the
original image (the process is on the [overview page](README.md)). The ongoing work does not
need them; the tools it uses are in `firmware/tools` itself (see
[firmware/README.md](../../firmware/README.md)).

Python 3, standard library only. Run them from `firmware/` like every other tool:
`.\t <tool> args` (Windows) or `./tb <tool> args`; the launcher finds them in this folder. The
shared helpers (`firmware/tools/me3k.py`: paths, `symbols.txt`, `out/`, the original image,
armcc) stay one folder up. Tools that compile need the vendor's compiler (see
[Repeating it](README.md#repeating-it)); the others only read the original image and the exports
in `firmware/out`.

## Reading the original

| Tool | Use it for |
|---|---|
| `dis <fn\|0xaddr> [...]` | Read an original function: annotated assembly (pool words as `&symbol` / `"string"` / `LPC_CAN2` / constant, `bl` with the callee's name, branch targets `>` and `-> +off`), then a summary of the pool and the calls (= the declarations the C file needs). Every function started here. `--summary`, `--grep RE`, `--range +A:+B` print only a part. |
| `offsets <sym\|0xaddr> [--span N]` | Layout of a global, firmware-wide: every offset accessed, width, read/write counts, bit-field operations, array indexing, addresses passed to calls, and the functions that use it. One literal base with offsets = a struct. |
| `table <addr\|sym[+off]> "<f:fmt> ..." [-n N]` / `--hex N` | Constant data as typed rows (struct letters `B H I b h i`, `Ns` raw bytes, `T` a 10-language text table, `S` a string pointer); pointers print as `&symbol+off`. RAM addresses show the **initial values** (the decompressed scatter-load data). Example: `table g_bmsCanPollCfg "frames:I count:B fmt:B tmo:H" -n 7`. |
| `strings [REGEX] [-i] [--noref]` | Printable strings with the functions that reference them (literal pools, `xrefs.tsv`) or contain them (`adr` strings). |
| `wordrefs <value\|lo-hi> ...` | Functions whose literal pools hold a value or an address in a range: who uses `LPC_SSP0`, a global, a table. |
| `asmgrep "<re1>; <re2>; ..." [--src]` | Find an instruction sequence in the original; `--src` only in functions already in `src` (a matched example of a code shape). |
| `calls callers\|callees <fn>`, `calls range <lo> <hi>` | Call graph from `out/instructions.tsv`; functions in an address range with size and number of callers / callees. |
| `callchain <fn>` | Every call chain from a function up to a root (a task, an interrupt handler). |
| `callargs <fn> [--names a,b,c] [--sort a1] [--tsv f]` | The arguments of every call to a function, firmware-wide (constants, symbols, `[g_x]` loads). Example: `callargs Eeprom_Write --names buf,ee,len --sort ee`. |
| `menumap [--fn F] [--strings] [--by-handler] [--tree SCREEN] [--new-handlers tsv]` | Stores of handler pointers into the menu table `g_menu` (`entry[idx].ok/back/up/down/text = fn`): the screens, their texts, the screen tree (follows OK handlers and the password gate), and handlers Ghidra had no function for. Source of `firmware/docs/menu.md`. |
| `eemap [--md f] [--tsv f]` | EEPROM map: each address with length, RAM buffer, load / save functions and the menu texts near the saver. Writes `firmware/docs/eeprom_map.md`. |
| `settings [--md f]` | Every menu editor that uses the shared number editor `g_numEdit`: title, limits, decimals, unit, the global it edits, the function that applies it, the EEPROM slots it saves. Writes `firmware/docs/settings_map.md`. |

## Writing and matching

| Tool | Use it for |
|---|---|
| `verify ["app/x*"] [-v]` | The proof: MATCH / MISMATCH per function (also NEAR, SAME, LIB, INSIDE, UNLINKED; see [the verifier](README.md#4-the-verifier)). Without a pattern: the full run and `build/verify_report.txt`. Prints only mismatches and the total unless `-v`. |
| `compare <file.c> <fn> [--diff [N]]` | Compiled function next to the original bytes; `--diff` only the differing instructions with N lines of context. |
| `shape <file.c> <fn>` | Mnemonic-level diff: the inserted or missing instructions once the layout has shifted. |
| `snip -e "<C>" \| <file.c> [--vs fn+0xOFF:N] [--best N]` | Compile a few lines and print the code compactly, optionally next to N original instructions. Takes `@{ A @\| B @}` templates (one line per combination, the best first). The fastest way to solve a register-choice puzzle. |
| `vgen <template.c> <fn>` | Variant search over a whole function: choice points `@{ A @\| B @}` (`@{#name ...@}` = sites that change together) in a copy of the source; every combination is generated and scored in parallel, the best are printed with their choices. |
| `variants <folder> <fn>` | Score a folder of ready-made candidate files. |
| `libmatch <file.c> <lo-hi> [--tsv out]` | Compile library source and find each of its functions in a range of the firmware (relocations masked): EXACT or a score; `--tsv` writes names for `set_symbols`. Library files carry `verify: unlinked-ok`, so functions the original linker dropped show as UNLINKED. |
| `armlib --range lo-hi --record` | Find ARM C library sections (armlib, microlib, fplib) in the image and record them in `config/libfuncs.tsv`; verify counts them as LIB. |
| `clonegen [--max-size N] [--families]` | Open functions whose code equals a matched one apart from symbols and callees: appends a renamed copy to that function's file (runs a full verify first). |
| `simplegen`, `calls2c <fn> +A:+B` | Generate trivial handlers (store a constant, call something); print a run of constant-argument calls as C. |
| `csvgen dis.txt B L S` | Turn the listing of a character-by-character CSV writer (`buf[len] = c; len++;`) into C. |
| `strexpand tpl.c out.c`, `autotestgen DIR` | `@S"text"` template lines into one `APPEND(c);` per character; generator for the five sibling auto-test report writers. |
| `swsim dis.txt FUNCADDR REG LO HI [END [START]]` | Simulate a `switch` dispatch from a saved `dis` listing: prints code offset -> case values. |
| `autosym` | Add every `g_unk_XXXXXXXX` / `k_unk_XXXXX` name used in `src` and `wip` to `symbols.txt`: use such names for new globals, then run it. |
| `todo [--stats] [--sort addr] [--range lo-hi] [-n N]` | Functions without a verified state (reads `build/verify_report.txt`; MATCH, NEAR, SAME, LIB, INSIDE count as done). Knows only Ghidra's functions. |
| `gaps [--min N] [--code]` | Image bytes no verified function covers, with the bytes Ghidra disassembled in each gap: code that never became a function. |
| `ghidra_sync` | Push `config/symbols.txt` into the Ghidra project and re-export `out/` in one headless run (finds a JDK 25 itself). |

Naming is shared with the ongoing work: `set_symbols` and `rename_unk` stay in `firmware/tools`
(see [firmware/README.md](../../firmware/README.md)). During the decompilation every naming step
ended with `ghidra_sync` and the full `verify`.

## Functions that could not be matched

| Tool | Use it for |
|---|---|
| `regmap <file.c> <fn>` | Proof for a NEAR function: translation validation of the whole function (see [compiler-rules.md](compiler-rules.md#not-11-but-proven-equivalent-near)). Prints PROVEN or where it fails. |
| `equiv <file.c> <fn> [--real f,g] [--budget N] [--arity f=N] [--time S]` | Differential test for a SAME function: original and compiled code in the emulator's CPU on the same fuzzed inputs (see [compiler-rules.md](compiler-rules.md#no-bin-match-same-effect-same)). Per-function options in `config/equiv_opts.tsv`. |
| `promote_near wip/x.c src/app/x.c Fn 0xADDR "what differs" [--append] [--same]` | Move a function from `wip` into `src` with its NEAR / SAME comment. Refuses to overwrite a source file without `--append` and refuses an address that is already MATCH. |
| `nearsurvey wip/x.c Fn...` | Survey functions in `wip` for promotion (runs `nearcheck` and `regmap`). |
| `nearcheck`, `deadregs` | Older, local checks of a not-1:1 function (only register renames? are the differing registers dead?). |

## Cautions

- `set_symbols` treats a second name at an existing address as a **rename**: never add aliases.
- `clonegen` clones and promoted functions live inside other source files: never rewrite a source
  file as a whole; edit or append, and commit first.
- `verify` also assembles `src/**/*.s` (the RTOS port, start-up) and writes `INSIDE` lines for
  Ghidra entries inside a matched function.
- Long jobs (full `verify`, `equiv`) one at a time: they share the objects in `build/obj`.
- PowerShell 5.1 strips double quotes inside arguments of native programs: put C snippets for
  `snip` / `vgen` into a file instead of `-e "..."`. Variables do not survive between separate
  tool calls.

## Ghidra scripts (`firmware/scripts`)

Only needed to recreate the exports in `firmware/out` or to push new names into Ghidra. The
Ghidra project itself is not in git.

| Script | When |
|---|---|
| `Me3kSetup` | once, before the analysis of a new project: memory blocks, Thumb mode, functions from the vector table |
| `Me3kFixSwitches` | once, after the analysis: recovers the switch jump tables; run the analysis again afterwards |
| `Me3kXrefs` | writes `out/xrefs.tsv` (data references, used by `strings`) |
| `Me3kApplySymbols`, `Me3kExport`, `Me3kInsns` | run by `ghidra_sync`: push `config/symbols.txt` into Ghidra, write `out/functions.csv` and `out/instructions.tsv` |

## Files

| File | Written by | Read by |
|---|---|---|
| `firmware/out/functions.csv`, `instructions.tsv`, `xrefs.tsv` | the Ghidra scripts | almost every tool here |
| `firmware/config/symbols.txt` | `set_symbols`, `rename_unk`, `autosym`, by hand | everything, also the GCC build (`gcc_gen`) |
| `firmware/config/names_*.tsv` | by hand, `rename_unk`, `libmatch --tsv` | `set_symbols` |
| `firmware/config/libfuncs.tsv` | `armlib --record` | `verify` (LIB) |
| `firmware/config/equiv_opts.tsv` | by hand | `equiv`, `verify` |
| `firmware/config/equiv_cache.json` | `verify` | `verify` (only changed functions are tested again) |
| `firmware/build/verify_report.txt` | the full `verify` | `todo`, `gaps`, `clonegen` |
