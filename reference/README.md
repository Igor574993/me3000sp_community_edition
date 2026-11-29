# Reference material

Files of the vendor, kept unchanged for reference. Nothing here is built by this project.

| Folder | Content | Role |
|---|---|---|
| `firmware_V360/` | Sofar ME3000SP firmware V3.60 (ARM built 2025-01-08): `ARM.bin`, `DSPM.bin`, `DSPS.bin` | **The base of everything in this repository.** The source in `firmware/` is this `ARM.bin`; the tools check their results against it; the emulator was built from it; the "full" release package ships its two DSP files. |
| `firmware_v290/` | Sofar ME3000SP firmware V2.90 (ARM built 2021-05-25): ARM and DSP files as `.bin` and `.hex` | **For reference only.** An older version to compare with. Nothing in the project is derived from it or uses it. |
| `manuals/` | User manual; Pylontech RS485 protocol | Background for the device documentation in `firmware/docs/`. |

## About the V2.90 files

- The Community Edition is V3.60. Do not mix: the ARM firmware and the DSP firmware of one
  version belong together (see `docs/flashing.md`, "Two packages").
- The source, the symbol names and every address in the documentation describe V3.60. They do
  not apply to V2.90, whose code is laid out differently.
- The emulator can open the V2.90 `ARM.bin` to look at its screens and menus. It warns when it
  does: its simulated DSPs and battery behave the way V3.60 expects, so values, states and
  faults shown by an older version may be wrong (see `emulator/README.md`, "Other firmware
  versions"). The first time, it offers to search the functions it needs in the image and
  stores them as `ARM.sym` next to it (not in git).
- The `.hex` files hold the same content as the `.bin` files.

SHA-256 of the ARM images: V3.60 `6ae23c9e…448d130e`, V2.90 `aa962e54…2a28f000`.
