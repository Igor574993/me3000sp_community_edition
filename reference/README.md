# Reference material

Files of the vendor, kept unchanged for reference. Nothing here is built by this project.

| Folder | Content | Role |
|---|---|---|
| `firmware_V364/` | Sofar ME3000SP firmware V3.64 (ARM built 2025-05-22): `ARM.bin`, `DSPM.bin`, `DSPS.bin`, and a generated `ARM.hex` | **The version the Community Edition is built on.** The release package ships its two DSP files; the controller reports "V364" and expects it from the DSPs. Its ARM changes that matter are in the source. Also the way back to Sofar's V3.64. |
| `firmware_V360/` | Sofar ME3000SP firmware V3.60 (ARM built 2025-01-08): `ARM.bin`, `DSPM.bin`, `DSPS.bin`, and a generated `ARM.hex` | **The image the source was recovered from.** The source in `firmware/` started as this `ARM.bin`; the tools compare their results with it (its pinned constants, the islands); the emulator was built from it. Its DSP link is the same as V3.64's. Also the way back to Sofar's V3.60. |
| `firmware_v290/` | Sofar ME3000SP firmware V2.90 (ARM built 2021-05-25): ARM and DSP files as `.bin` and `.hex` | **For reference only.** An older version to compare with. Nothing in the project is derived from it or uses it. |
| `firmware_v300/` | Sofar ME3000SP firmware V3.00 (ARM built 2021-08-16): ARM and DSP files as `.bin` and `.hex` | **For reference only**, like V2.90. |
| `manuals/` | User manual; Pylontech RS485 protocol | Background for the device documentation in `firmware/docs/`. |

## About the V2.90 and V3.00 files

- The Community Edition is built on V3.64. Do not mix: the ARM firmware and the DSP firmware of
  one version belong together (see `docs/flashing-details.md`, "The package").
- The source, the symbol names and every address in the documentation follow the V3.60 image
  the source was recovered from (V3.64's code is laid out a little differently). They do not
  apply to V2.90 or V3.00 either.
- The emulator can open the V2.90 and V3.00 `ARM.bin` to look at their screens and menus. It warns when it
  does: its simulated DSPs and battery behave the way V3.60 expects, so values, states and
  faults shown by an older version may be wrong (see `emulator/README.md`, "Other firmware
  versions"). The first time, it offers to search the functions it needs in the image and
  stores them as `ARM.sym` next to it (not in git).
- The `.hex` files hold the same content as the `.bin` files.

They are also what an inverter on one of these versions needs as its way back (see
`docs/flashing-details.md`, "Before you start"). They are not needed as steps of an update.

SHA-256 of the ARM images: V3.64 `e8870f1b…5ba4da6bf`, V3.60 `6ae23c9e…448d130e`, V3.00 `e439a769…5773684f`, V2.90 `aa962e54…2a28f000`.

## The V3.64 and V3.60 `ARM.hex` are generated

The vendor's V3.64 and V3.60 packages have no `.hex` files ([what that does to an older
inverter](../docs/unbricking.md#why-sofars-own-download-can-do-this)). Their `ARM.hex` here was made from
the vendor's `ARM.bin` with `firmware/tools/bin2hex.py`; it holds the same bytes from 0x18000. The recipe is proven on the versions that come with both files:
`bin2hex.py --check` rebuilds the vendor's `ARM.hex` of V2.90 and V3.00 byte for byte.

The DSP files of V3.64 and V3.60 exist as `.bin` only. The vendor's DSP hex files are cut at the section
ends of the DSP program, which cannot be recovered from a `.bin`.

Boot loader v1 (most older inverters) installs only `ARM.hex`, v2 `ARM.bin` first. For the vendor's V3.64 or V3.60,
use these folders rather than the official downloads, which have no `ARM.hex` (see `docs/flashing-details.md`,
"Use ARM.hex").
