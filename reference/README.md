# Reference material

Files of the vendor, kept unchanged for reference. Nothing here is built by this project.

| Folder | Content | Role |
|---|---|---|
| `firmware_V360/` | Sofar ME3000SP firmware V3.60 (ARM built 2025-01-08): `ARM.bin`, `DSPM.bin`, `DSPS.bin` | **The base of everything in this repository.** The source in `firmware/` is this `ARM.bin`; the tools check their results against it; the emulator was built from it; the "full" release package ships its two DSP files. |
| `firmware_v290/` | Sofar ME3000SP firmware V2.90 (ARM built 2021-05-25): ARM and DSP files as `.bin` and `.hex` | **For reference only.** An older version to compare with. Nothing in the project is derived from it or uses it. |
| `firmware_v300/` | Sofar ME3000SP firmware V3.00 (ARM built 2021-08-16): ARM and DSP files as `.bin` and `.hex` | **For reference only**, like V2.90. |
| `manuals/` | User manual; Pylontech RS485 protocol | Background for the device documentation in `firmware/docs/`. |

## About the V2.90 and V3.00 files

- The Community Edition is V3.60. Do not mix: the ARM firmware and the DSP firmware of one
  version belong together (see `docs/flashing-details.md`, "The package").
- The source, the symbol names and every address in the documentation describe V3.60. They do
  not apply to V2.90 or V3.00, whose code is laid out differently.
- The emulator can open the V2.90 and V3.00 `ARM.bin` to look at their screens and menus. It warns when it
  does: its simulated DSPs and battery behave the way V3.60 expects, so values, states and
  faults shown by an older version may be wrong (see `emulator/README.md`, "Other firmware
  versions"). The first time, it offers to search the functions it needs in the image and
  stores them as `ARM.sym` next to it (not in git).
- The `.hex` files hold the same content as the `.bin` files.

They are also what an inverter on one of these versions needs as its way back (see
`docs/flashing-details.md`, "Before you start"). They are not needed as steps of an update.

SHA-256 of the ARM images: V3.60 `6ae23c9e…448d130e`, V3.00 `e439a769…5773684f`, V2.90 `aa962e54…2a28f000`.

## The V3.60 `ARM.hex` is generated

The vendor's V3.60 package has no `.hex` files. `firmware_V360/ES3000firmware/ARM.hex` was made
from the vendor's `ARM.bin` with `firmware/tools/bin2hex.py`; it holds the same bytes
(354,508 from 0x18000). The recipe is proven on the versions that come with both files:
`bin2hex.py --check` rebuilds the vendor's `ARM.hex` of V2.90 and V3.00 byte for byte.

The DSP files of V3.60 exist as `.bin` only. The vendor's DSP hex files are cut at the section
ends of the DSP program, which cannot be recovered from a `.bin`.

The inverter prefers `ARM.hex` over `ARM.bin` when both are on the card, and on a real
inverter the update from the hex file proved much more reliable. For the vendor's V3.60, use
this folder rather than the official download, which has no `ARM.hex` (see `docs/flashing-details.md`,
"Use ARM.hex").
