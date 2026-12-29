# The Wi-Fi module itself: a developer's guide

The ME3000SP has a Wi-Fi module: inside the case on older units (only a pull-out antenna is
outside), a plug-in stick on a 9-pin D-sub port on newer ones ([two revisions](hardware.md#two-revisions-of-the-inverter)). Either way it is a separate
device with its own processor and firmware: the Community Edition does not run on it and does not
change it. This page gathers what is known about the module and its firmware, for developers who
want to understand it, add to the [Wi-Fi Module screen](#what-the-community-edition-could-add), or
reason about what a module could do to the inverter.

Two viewpoints, kept apart:

- **The controller's side of the link**: how the controller's firmware talks to the module over
  UART0 (Modbus functions served, the icon, the factory test, the serial update path, the AT
  commands seen on a real module): [wifi-interface.md](wifi-interface.md).
- **The module's side** (this page): what the module is, how its firmware is built, its AT
  command set, how it polls the inverter, and the one capability that matters for safety: a logger
  can, in principle, reflash the inverter.

Nothing on this page comes from a schematic or from the vendor. It is pieced together from the
controller firmware, from a real module answering AT commands once on an inverter, and from reading
a later, publicly downloadable Solarman logger firmware for reference. No module firmware is shipped
in this repository and none has been flashed to any device.

> **Disclaimer: this is not the ME3000SP's own module firmware.** Much of what follows was learned
> by unpacking a Solarman logger firmware image (`LSW3_15_FFFF_1.0.96`) found on the web. That image
> is a **different generation and probably different hardware** from the module inside the ME3000SP:
> it reports SDK `4.13` on an **RDA5981** chip, while the ME3000SP's module reports `4.01.51` and is likely the
> older HF-LPB100 / HF-A11 line. Command sets, formats and internals overlap but **do not match
> fully**; see the differences noted throughout. Treat everything here as "likely also true on
> the ME3000SP's module, confirm by hand", not as fact about it. Doing anything real with the module (a
> custom build, an MQTT firmware, a safe update) would still require obtaining the **right firmware
> for the ME3000SP's actual module**, which this project does not have.

## What the module is

A **Hi-Flying serial-to-Wi-Fi module** (the HF-LPx / USR-WIFI232 AT-command family) with a
**Solarman logger application** on top. It reads the inverter over a serial Modbus link like any
other data logger and sends the readings to the SolarmanPV portal; it also hosts a small set-up web
page and an access point for configuration.

Two generations are relevant, and **they are not the same hardware or firmware**:

| | The module in the ME3000SP | A later Solarman logger firmware (read for reference) |
|---|---|---|
| `AT+VER` | `4.01.51` | `4.13.23-YZ` |
| Web / portal version | `Ver:1.0.65` | `LSW3_15_FFFF_1.0.96` |
| Generation | older HF-LPB100 / HF-A11 line (likely) | HF-LPBX300 family, chip **RDA5981** (ARM Cortex-M, mbed-os) |

Inverters with the module built in do not all have the same generation: one ME3000SP with built-in
Wi-Fi was reported running a Sofar build of the newer line (`MW3_15_2701_1.19`, SDK `4.13`, RDA5981).
The **SDK version on the Wi-Fi screen** tells them apart: `4.01.x` is the older generation, `4.13.x` the
RDA5981 one. The web / portal number does not: the same application number (for example `1.0.65`)
exists as builds for both generations. Firmware for one generation must never be put on the other.

So the firmware that was decompiled for insight is a *cousin* of what is in the ME3000SP, not the
same build. Command sets and formats mostly carry across, but **not always**; see the cautions
below. Treat everything derived from the later firmware as "likely also true on the ME3000SP's module, confirm by
hand".

## How the module firmware is packaged

The reference firmware ships as a single image file:

```
0x000  "HF-LPBX300 Image"   16-byte magic, the module family tag
0x010  u32                  payload length
0x014  u32                  checksum (CRC-32 of the payload)
0x018  u32                  (flags)
0x01C  u32                  unpacked length
0x020  u32                  (reserved)
...    zeros up to 0x100
0x100  LZMA "alone" stream  5D 00 10 00 00 (lc3 lp0 pb2, 1 MB dict) + 8-byte length
```

Unpacked, it is a Cortex-M application with a vector table at the start (load address 0x1800C000 for
the RDA5981 build). The application is built from:

- **Hi-Flying's SDK**: the `AT+…` command set with help texts, the set-up web pages, the access
  point at `10.10.100.254`, NTP, and an over-the-air update path.
- **Solarman's logger** on top (symbols prefixed `yz_` / `YZ_`): polling the inverter, buffering
  data in flash when offline, and the server connection. One firmware serves many inverter makes
  (Deye, Sofar, Omnik, Kehua and others) selected at runtime by a configuration block the server
  fills in per model.

## The only check on a module firmware update (OTA)

When a new module image is pushed over the air, the module validates it with exactly two tests:

1. the first 16 bytes equal `HF-LPBX300 Image`, and
2. a CRC-32 over the payload matches the word in the header.

That is all. The consequences for developers:

- **No hardware-type check.** The image is accepted whether it was built for one sister module or
  another in the same family. Cross-*family* is stopped only by the magic string, enforced by the
  *receiving* device, not by anything in the file.
- **No signature.** The CRC-32 is an integrity check, not authenticity: anyone can build a valid
  image. There is no cryptographic protection against a tampered or third-party image.

This is why "could the wrong firmware brick it" cannot be answered from the file alone: the only
thing between "refused" and "accepted" is a 16-byte string, so the real module's generation would
have to be confirmed before trusting any particular image. (This project does not flash module
firmware, so the question stays academic here.)

## The AT command set

The module speaks the Hi-Flying AT command set, extended by Solarman. The commands the real module
in the inverter answered, and how the controller enters and leaves command mode (`+++` / `a`,
`AT+ENTM`), are documented from the device in
[wifi-interface.md](wifi-interface.md#the-modules-at-commands). The reference firmware's full set
falls into three groups:

- **Standard Hi-Flying**, including the nine the Community Edition's Wi-Fi screen already reads:
  `AT+WSLK`, `AT+WANN`, `AT+WMODE`, `AT+WAP`, `AT+MID`, `AT+VER`, `AT+WAKEY`, `AT+WSKEY`, `AT+WEBU`;
  plus others of interest: `AT+WSLQ` (signal), `AT+WSCAN`, `AT+TCPLK` (cloud-link state),
  `AT+WEBVER`, `AT+HWVER`, `AT+BVER`, `AT+ENTM` (back to pass-through), `AT+H` (help).
- **Solarman** (`AT+YZ…`, `AT+INVDATA`, `AT+DEVICENUM`, `AT+MTYPE`, `AT+KEY`, …). Most `AT+YZ*`
  help texts are copy-paste and say nothing about what the command does.
- **Device-changing / destructive**: these erase or reconfigure the module and must **never** be
  sent from the inverter: `AT+RELD`, `AT+FCLR`, `AT+FFCLER`, `AT+CFGTF`, `AT+WRMID`, `AT+WSMAC`,
  `AT+FLASH`, `AT+HFSW`, `AT+UPURL`, `AT+OTA`, `AT+UPGRADE`, `AT+SUPDATE`, `AT+INVUPURL`,
  `AT+FACTORYTEST`, `AT+TEST*`, `AT+RFTESTMODE`, `AT+TXPWR`.

Replies use `+ok=value` or `+ERR=code`, each followed by a blank line (`\r\n\r\n`), the framing the
Community Edition's reader already parses.

**Command sets differ by generation.** For example the real module answers `AT+LVER` (a vendor
layer string) and `AT+WSSID`, while the later reference firmware has no `AT+LVER` and spells the
STA-SSID command `AT+WSSSID` (three S's). Never assume a command exists on the ME3000SP's module because it is
in the reference firmware, or the other way round; read-only commands can be checked by hand on the
real module (send them without an `=`).

## How the module polls the inverter

The logger's inverter link is **plain Modbus RTU** over its serial UART:

```
addr, func, reg_hi, reg_lo, cnt_hi, cnt_lo, crc_lo, crc_hi      (CRC-16, init 0xFFFF)
```

It builds the frame from a six-byte request (function + start register + count; for Sofar inverters these are in its firmware), writes the
slave address, appends the CRC-16, sends it, and accepts the reply when the address and function
echo back. It scans slave addresses and retries until it finds the inverter.

This matches Sofar's controller exactly on the other end. The controller is the Modbus **slave**
(see [rs485-modbus.md](rs485-modbus.md)); the same 6-byte-header-plus-CRC framing, and the logger's
live poll uses **function 0x03** (read registers), which Sofar answers directly. The logger does
**not** use the Sofar-specific high function codes (passive mode, heartbeat, the battery blocks)
that the Community Edition and the Sofar tools use: it sticks to generic register reads. For
Sofar inverters the lists are in the module's firmware: for a storage inverter 0x0200 (47 registers) and 0x022A (28), and the device information
([below](#which-firmware-version-the-cloud-sees-v364)).

The logger also *writes* to the inverter: it sets the clock (a drift-correcting sync, consistent
with Sofar's set-clock function). So a stock logger is not read-only toward the inverter.

### Which firmware version the cloud sees: V364

**To the cloud, an inverter with the Community Edition reports the same software version as one with Sofar's V3.64: `V364`.** The
module asks for it, the inverter answers, and the module passes the answer on unchanged:

1. The module reads the device information: function 0x04, registers 0x2000..0x200F (`01 04 20 00 00 10`), before it reads the live data.
2. The inverter answers with (`DeviceInfo_Fill`, `ee_misc.c`):

   | Registers | Content | Community Edition 4.2, tried in the emulator |
   |---|---|---|
   | 0x2001..0x2007 | serial number | the inverter's |
   | **0x2008, 0x2009** | **software version of the controller** (`k_fwVersion`) | **`V364`** |
   | 0x200A, 0x200B | hardware version (EEPROM; V100 unless something else was written) | `V100` |
   | 0x200C, 0x200D | version of one DSP | `V364` |
   | 0x200E, 0x200F | version of the other DSP | `V364` |

3. The module copies the four texts, 16 bytes, unchanged into the live data it sends to the portal, right after the converted readings
   (storage inverter, type 0x2703: offset 0xA0, counted from the first reading).

**The number of the Community Edition (4.2) is not sent.** It is in register 0x1273 only, and neither logger firmware contains a read of
that register. It is not a secret either: somebody who sends a Modbus read of 0x1273 through the module gets it.

Why V364: the controller compares this text with the versions the two DSPs report, and the DSPs run Sofar's V3.64. So the
text has to stay the Sofar version the Community Edition is built on; it is not there to hide anything.

What follows from it: the portal and Sofar's support cannot tell the Community Edition from Sofar's V3.64 by the version. **Tell the support that
you run the Community Edition** when you ask for help.

Where this comes from: the inverter's side from the source and the emulator; the module's side from reading two Solarman firmwares, both
numbered 1.0.96 (the older and the newer generation, which do the same here). The module of the ME3000SP it was compared with runs 1.0.65, which was not read.
What the portal then shows on its pages was not checked.

### Version responses differ, and that is fine

The Community Edition shows the module's `AT+VER` and `AT+MID` values **raw**, without parsing or
version-checking. The two generations answer `AT+VER` differently (`4.01.51` vs `4.13.23-YZ`), and
`AT+WEBVER` differently again (`1.0.65` vs `LSW3_15_FFFF_1.0.96`), but because the Community Edition
never interprets these strings, nothing breaks: a different module would simply display whatever it
returns (capped to the field width). The real compatibility line between generations is the
hardware/SDK, not the protocol or the command framing.

## A logger can reflash the inverter: treat it as untrusted

The most important finding for the Community Edition is a safety one. The reference logger firmware
contains a complete path to **push a firmware image into the inverter over the serial bus**,
initiated from the cloud:

1. The cloud sends a command frame; the logger switches on a 16-bit command code and, for the
   firmware-update codes, reads a file header and routes by a CPU-type byte.
2. It validates the payload with a **CRC-32 only** (a model string in the header merely says whether
   a CRC follows: there is **no inverter-model gate and no signature**).
3. It puts the inverter into a download mode with a short "enter" command, then streams the image in
   **raw 1 KB blocks** over the serial bus (no Modbus wrapper around the payload), driving an
   erase/LCD handshake, and ends with a short "finish" sequence.

The exact "enter download" / "go" trigger bytes are **not in the firmware**: they come from a
per-model configuration that is filled at run time. So the image proves the
*mechanism* (cloud → logger → raw firmware stream into the inverter, gated only by a CRC-32) but
does not contain the Sofar-specific frames. Whether it can drive the ME3000SP depends on the
inverter accepting the block protocol and on the server actually serving a Sofar image. The
boot loader v2 (the newer board, the one with the port for a stick, and at least one older board) does take a file on UART0, but as
XMODEM and after a Modbus command; v1 (other older boards) has no serial port code
([bootloader.md](bootloader.md)).

The capability is nonetheless real, generic and unauthenticated. The firm takeaway:

> **Treat the Wi-Fi logger as able to reflash the inverter. Keep it off any update server that is
> not under your control.**

The Community Edition itself has no network and cannot be reached this way; this is about the
module, which does have a network. Note that the controller firmware *also* exposes a serial update
path on UART0 (started by a Modbus command, XMODEM); that one is described from the controller side
in [wifi-interface.md](wifi-interface.md#firmware-update-through-the-module). The Community Edition
refuses that command, and every change of settings from the module, unless *Community Extras → Wi-Fi Module → Updates by Wi-Fi* is on (off by
default), and *Wi-Fi Link* can cut the module off altogether
([details](wifi-interface.md#community-extras--wi-fi-module--updates-by-wi-fi)).

## MQTT and Home Assistant: a maybe through the module

Because the module (not the controller) is the one part with a network, it is also where a direct
MQTT or Home Assistant integration could live. A replacement firmware for the module could read the
inverter over the same serial Modbus link and publish MQTT itself, with no extra hardware. That is a
*maybe*, not a plan: it needs the module's own firmware (which this project does not have) and it
would run on the module, not in the Community Edition. The user-facing version of this is in
[limits.md](limits.md#mqtt-home-assistant-cloud). Today the supported route is a bridge on the RS485
port (for example sofar2mqtt), which the Community Edition supports well.

## What the Community Edition could add

The Wi-Fi Module screen (Community Extras → Wi-Fi Module → Module Details) reads the module and shows
Router, IP, Mode, Own AP, Module ID and Firmware, reusing the `+ok=` query machinery
([wifi-interface.md](wifi-interface.md#community-extras--wi-fi-module)). Two read-only fields look
worth adding, both answered by the reference firmware:

| Field | AT query | Returns | Why |
|---|---|---|---|
| **Signal** | `AT+WSLQ` | RSSI in dBm | "is my Wi-Fi strong enough", the field a logger screen most wants |
| **Cloud link** | `AT+TCPLK` | TCP link up/down | tells a router problem apart from a cloud problem |

Cautions for anyone implementing this:

- **Read-only only.** Never send any device-changing command (see the destructive list above). The
  screen must only read.
- Each extra query costs roughly one 160 ms task pass; keep the poll list short so UART0 is not
  starved and the screen stays responsive.
- Show whatever comes back raw (as the screen already does for the version), do not parse or
  validate, so an older module that answers differently still shows something.
- **Verify every new command on the real module before shipping.** The ME3000SP's module is the `4.01.51` generation;
  the formats above were read from the `4.13` reference firmware and may differ.
- **Try it in the emulator first.** `emulator/emu/wifi.py` is a stand-in for the module (normal
  and command mode, the read-only queries with invented values; [emulator/README.md](../emulator/README.md#wi-fi-module)).
  Add the new query there, and the release test group `wifi` checks that the screen sends only
  read-only queries and always ends with `AT+ENTM`.

## Why the module can come up in command mode

The module's serial link has two modes: **pass-through** (also called throughput: bytes flow
between the inverter and the network, which is normal operation) and **command** mode (the module
itself answers `AT+…` and does **not** poll the inverter, so the controller's Wi-Fi icon stays
away). The controller's Wi-Fi screen enters command mode on purpose to read the module and leaves
with `AT+ENTM`; but the module is sometimes *found* in command mode after a plain restart, with
nothing on the controller side having asked for it. Reading the reference firmware explains the
mechanism:

- The work mode is a **persisted setting, not re-decided at each boot.** It is a single byte in the
  module's configuration block, set by `AT+TMODE` (`=throughput` stores 0, `=cmd` stores 1). The
  whole config block lives in flash (in fact two copies, for safety) and is restored into RAM when
  the module starts. So the module boots into **whatever mode was last saved**; there is no
  "default to command mode on reset" anywhere in the firmware.
- `AT+TMODE` changes the byte and the firmware saves the config immediately. `AT+ENTM` forces
  pass-through live, regardless of the saved byte, which is exactly why the controller sends it
  after every read.
- There is a *separate* thing that also logs "go to command mode": a **SmartLink / SmartConfig**
  Wi-Fi-provisioning channel over UDP. That is a network command channel used while setting up
  Wi-Fi, **not** the serial work-mode byte; the two should not be confused.

So a module that restarts into command mode had command mode *saved* (or a provisioning/boot step
wrote it). What this reference firmware cannot tell us is which of those applies to **the ME3000SP's** module,
because it is a different generation. That is a one-line check on the real module: `AT+TMODE` reads
the stored byte, and `AT+TMODE=throughput` would make pass-through stick if the saved value is the
cause. Until then, the controller's `AT+ENTM`-after-every-poll is the correct and sufficient
workaround.

### Can the controller's Wi-Fi screen leave the module in a bad state?

No, and this was checked on both sides, because it is a fair worry (the screen deliberately drops
the module into command mode to read it).

- **`AT+ENTM` only clears a RAM flag.** In the firmware it is a three-instruction stub: it writes 0
  to the live command-mode flag and returns. It does **not** write the persisted work-mode byte,
  does **not** save anything to flash, and does **not** reboot. `+++` *sets* that same RAM flag and
  `AT+ENTM` *clears* it: the enter/leave cycle is entirely in RAM, so nothing it does survives a
  power cycle. A module always comes back up in its *saved* mode.
- **The controller only ever reads.** Its sender can emit just `AT+<command>\r\n` or a raw literal,
  and every literal it uses is a read-only query (`WSLK WANN WMODE WAP MID VER WAKEY WSKEY WEBU`,
  none with an `=`) or one of `+++` / `a` / `AT+` / `AT+ENTM`. There is no code path that can send a
  `=`, `AT+WRMID`, `AT+RELD`, `AT+FLASH`, a reboot, or any other config- or flash-changing command.
  So the screen **cannot** alter the module's stored configuration.
- **It always ends with `AT+ENTM`**, on every path (success, "found already in command mode", and
  the partial-handshake case), re-sends it if unconfirmed, and a read that has started runs to the
  end even if the screen is closed.

The only residual risk is transient: if the controller lost power *between* `+++` and `AT+ENTM`,
the module would stay in command mode (not polling) until the next time the screen reads it (which
sends `AT+ENTM` again) or the module is power-cycled, and because the flag is in RAM and the saved
config is untouched, nothing persists. (The byte-level proof is from the reference firmware; the
behaviour matched the real module on the inverter: the Wi-Fi icon returns and the screen shows
"command mode fixed".)

## What is still not known

- The exact part number and chip of the module in the ME3000SP. The `4.01.51` version suggests the
  older HF-LPB100 / HF-A11 line; the reference firmware is the newer RDA5981 LPBX300 family.
- Why the ME3000SP's module is sometimes found in command mode after a restart. The mechanism is understood
  (a persisted mode byte, restored at boot; see
  [above](#why-the-module-can-come-up-in-command-mode)); what remains is an on-device question:
  read the module's saved byte with `AT+TMODE`, and whether Sofar's factory test writes it (the
  boot loader v1, on the older board with the built-in module, does not touch the serial port). The Community Edition's `AT+ENTM` after every poll is the right lever regardless.
- Which pins carry the serial link, and whether the controller can reset or power-cycle the module
  (no GPIO for that has been found).

## See also

- [wifi-interface.md](wifi-interface.md): the controller's side of the link, in full.
- [rs485-modbus.md](rs485-modbus.md): the Modbus protocol the logger uses to poll the inverter.
- [limits.md](limits.md#mqtt-home-assistant-cloud): the user-facing "can it do MQTT" answer.
- [hardware.md](hardware.md): the whole board and what is connected to what.
