# The link between the controller and the Wi-Fi module

What the controller's firmware shows about the Wi-Fi module (built in on older units, a plug-in stick on newer ones,
see [two revisions](hardware.md#two-revisions-of-the-inverter)):
how it is connected, what it can ask the inverter, and what the controller does on that link. The
module itself has its own processor and firmware, which this project does not run; everything
here is seen from the controller's side. For the module's own side (what it is, its firmware, its
full AT command set, and the fact that a logger can reflash the inverter), see
[wifi-module.md](wifi-module.md). For the whole board see [hardware.md](hardware.md).

All of this is in Sofar's code (V3.64) and unchanged in the Community Edition, except the three
*Community Extras* sections below. Names refer to
`firmware/src/app/`.

## Summary

| Item | Value |
|---|---|
| Port | UART0 of the LPC1768, 9600 baud, 8N1, interrupt driven, 256-byte ring buffers |
| Wiring | point to point: no RS485 direction pin (UART2 drives P2.4, UART3 P2.13; UART0 none) |
| Protocol | Modbus RTU; the controller is the slave, the module asks |
| Addresses accepted | 1 and 0x88 only, whatever the Modbus address set in the menu |
| Functions | the full set of the deferred RS485 replies (`Modbus_SlaveDispatchFull`), see below |
| Shown on the display | the Wi-Fi logo on the status line, for a while after each request |
| Firmware update | XMODEM-1K on this port, started by registers 0x0438 / 0x0439; refused unless [Updates by Wi-Fi](#community-extras--wi-fi-module--updates-by-wi-fi) is on |
| Factory test | "AT+" sent to the module every 4 s while DSP parameter 0x39 bit 7 is set |
| Task | `Task10_Uart0` (priority 10), woken every 160 ms by TIMER1 |

## Why UART0 is the Wi-Fi module

Three independent signs, none of them a schematic:

1. **The icon.** Every complete request on UART0 sets `g_uart0ActivityTimer = 30`
   (`uart0_rx.c`), and while it runs the home screen draws `k_iconWifi` (32 x 15 pixels, at
   0x63FDA in V3.60) at x = 0x45 on the status line (`status_icons.c`). The picture is the
   Wi-Fi logo, "Wi" filled and "Fi" outlined:

   ```
   ...##########################...
   ..################...........#..
   .############..##.........##..#.
   ###.###.###.#..##..######.##..#.
   ###..#...#..####...######.....#.
   ###..#...#..#..#...##.....##..#.
   ####.#.#.#.##..#...######.##..#.
   ####...#...##..#...######.##..#.
   #####..#..###..#...##.....##..#.
   #####..#..###..#...##.....##..#.
   .###############..............#.
   ..#############..............#..
   ...##########################...
   ```

2. **The AT command.** The factory test sends `AT+` CR LF on UART0 (see [below](#the-factory-test)).
   Serial-to-Wi-Fi modules take AT commands; an RS485 bus or a PC tool would not.
3. **The wiring.** UART0 has no direction pin, so it is not on an RS485 transceiver like the two
   other Modbus-capable ports.

So when the Wi-Fi logo appears now and then at the top of the display, the module is polling the
inverter. When it never appears, the module is not talking to the controller (switched off,
broken, or not yet configured).

## Receiving a request

`Task10_Uart0` sets UART0 up (`Uart0_Setup`) and then waits on its semaphore, which TIMER1 (10 ms)
posts every 16th tick. Each time it drains the ring buffer through `Uart0_RxFrame`:

| Step | What happens |
|---|---|
| byte 0 | must be 1 or 0x88 (`MODBUS_ADDR_SOFAR`); anything else is skipped |
| bytes 1..5 | function code and four header bytes |
| after byte 5 | the rest of the length comes from the function code: 0x02 → 8; 0x13, 0x21, 0x07 → 2 x n + 2; 0x51 → n + 2; 0x38 → byte 4 + 1; 0x60 → 3; 0x10 → 2 x n + 3 (2 when n = 0); others → 2 (the CRC). n = bytes 4..5 |
| length > 120 | the request is dropped |
| complete | `Uart0_HandleFrame`: dispatch, send the reply on UART0, `g_uart0ActivityTimer = 30` |
| gap | each byte sets `g_uart0RxTimeout = 50`; `Uart0_RxTimeoutTick` (TIMER1) counts it down and restarts the frame at 0, so a gap of 0.5 s between bytes drops a part frame |

The RS485 port (`Rs485_RxFrame`) is the same state machine with three differences: it also takes
its own address and the broadcast 0, it knows function 0x41, and its 0x51 length is computed
differently.

## What the module can ask

While [Updates by Wi-Fi](#community-extras--wi-fi-module--updates-by-wi-fi) is off (the default), only requests that read, set the clock, are a
passive-mode command or start a battery module read (0x1300) are carried out **[CE]**; the table is Sofar's full set.

`Modbus_SlaveDispatchFull` (`modbus_dispatch.c`) serves UART0. RS485 uses it too, for the
functions it answers later from Task09 ("deferred" in [rs485-modbus.md](rs485-modbus.md#function-codes)).

| Function | Handler | Note |
|---|---|---|
| 0x03, 0x04 | read registers | the whole register map, including the [CE registers](rs485-modbus.md#community-edition-registers) |
| 0x10 | write registers | settings, the passive-mode registers 0x1211..0x122F, the update request 0x0438 / 0x0439 (refused unless Updates by Wi-Fi is on) |
| 0x01, 0x02 | DSP link commands, set the clock | |
| 0x07, 0x13 | write DSP parameters | |
| 0x21 | write the serial number | |
| 0x30..0x38 | clear counters / events, country defaults, watched events | |
| 0x40 | set the country | |
| 0x50, 0x51, 0x60 | energy history, SD card records | |
| 0x61..0x63 | battery data, modules, clusters | |
| other | no reply | exception 7 while Updates by Wi-Fi is off **[CE]** |

The address rules are those of RS485: writes (0x10) and reads above 0x1000 are carried out but not
answered when sent to 0x88, so a client on this port uses address 1.

Not on this port: 0x39 (Modbus address), 0x41 (EPS mode), 0x42..0x49 (Sofar's passive-mode
functions, language, heartbeat). The module can still control passive mode through the registers
0x1211..0x122F; the executor then uses its second set of result codes
([passive_commands.md](../firmware/docs/passive_commands.md)).

Requests from the module do not count as "remote alive" for the passive-mode timeout (register
command 0x104): only requests on RS485 and the heartbeat command do. A controller that talks only
through the module must send the heartbeat (register 0x1211).

## Keeping the port alive

`g_uart0Timeout` (`uart0_timeout.c`) is ticked once a second by `Task09_PeriodicJobs`. Every time
the controller finishes sending something on UART0 the count goes back to 0 (`Uart0_IntTransmit`).
After 600 ticks, 10 minutes without a reply sent, `Uart0Timeout_Reinit` runs `Uart0_Setup` again.
That frees the port if its transmit interrupt got stuck; it does nothing to the module.

## The factory test

Bit 7 of DSP parameter 0x39 (`g_dspParam39`) switches the controller into a test mode; the same
bit runs the battery link test and keeps the RTC and SD faults in register 0x242. On UART0:

- `Task09_PeriodicJobs` calls `Uart0_AtPoll` every 4 s (`g_stateFlags.atPollDiv`), which sends
  `AT+` CR LF (`Uart0_SendAt`). `AT+` is the empty test command of Hi-Flying style serial Wi-Fi
  modules, answered `+ok` in their command mode.
- `Task10_Uart0` stops answering Modbus and only checks whether any byte arrives: a byte clears
  `g_uart0SilentPolls` and `armFaults.uart0Silent`; 200 polls (about 32 s) without one set
  `armFaults.uart0Silent`, bit 9 of register 0x242 (`ARMFAULT_UART0_SILENT`).

The content of the answer is not checked. The flag is not shown on the display.

## Firmware update through the module

Sofar's firmware has a second update path besides the SD card, all on UART0
(`fw_update.c`, `xmodem.c`). It is started with function 0x10, from any port:

1. Register 0x0438 = 1 (controller), 2 (DSPM) or 3 (DSPS). Other values: exception 7, the same
   code the Community Edition gives while *Updates by Wi-Fi* is off ([below](#community-extras--wi-fi-module--updates-by-wi-fi)).
2. Register 0x0439 = 0x60 or 0, written directly after 0x0438 (the last register written must be
   0x0438, otherwise exception 2; other values: exception 8). It is stored as
   100 x value (`g_fwUpdateReq.baud`, 0x60 → 9600) but never read; the port stays at 9600.
   This sets `g_fwUpdatePending`.
3. `Task06` sees the flag and runs `FwUpdate_Xmodem`:
   - **Controller (1):** writes 0xA5 to EEPROM 0x2000 and 0x6000 and jumps to the boot loader. The
     SD card path writes 0xAA instead ([flashing-details.md](flashing-details.md)). What
     happens next depends on the boot loader ([bootloader.md](bootloader.md#the-update-over-the-serial-port)):
     - *Boot loader v2 (the newer board, and at least one older one):* it **erases the application at once**, then receives the
       file with XMODEM-1K on UART0. If the file does not come or breaks off, the inverter has no
       application any more and waits for a new attempt.
     - *Boot loader v1:* it does not know 0xA5 and has no serial port code. It
       starts the application again; nothing is installed.
   - **DSPM (2) / DSPS (3):** puts the DSP into its updater (`Dsp_Update('M' / 'S')`; on failure
     it sends `C` three times, then CAN three times, and stops), then sends `C` three times and receives the file with
     XMODEM-1K (`xmodemReceive`, after Georges Menie's): only 1024-byte packets (STX) with CRC-16
     are taken; a 128-byte packet (SOH) cancels. Each packet goes straight to the DSP as Intel-HEX
     records over UART1 (`DspUpg_SendHex`). The watchdog is stretched to 60 s meanwhile.

The Community Edition keeps this path, adds only setting the battery current to 0 A before the
jump to the boot loader, and has never tested it. **Use the SD card.** An update started from RS485
still waits for the file on UART0. The path is closed unless
[Updates by Wi-Fi](#community-extras--wi-fi-module--updates-by-wi-fi) is on (it is off by default), and
always with the [Wi-Fi Link](#community-extras--wi-fi-module--wi-fi-link) cut.

This is the path *the controller* offers. The module has a second, independent one: a reference
Solarman logger firmware contains a complete routine to **reflash the inverter from the cloud**,
streaming a firmware image into it over the serial bus, gated only by a CRC-32 (no signature, no
model check). Whether it can drive the ME3000SP is not decidable from the file, but the capability
is real and unauthenticated: a reason to treat any Wi-Fi logger as able to reflash the inverter and
to keep it off an update server you do not control ([wifi-module.md](wifi-module.md#a-logger-can-reflash-the-inverter-treat-it-as-untrusted)).

## What Sofar's firmware never does on this link

- It never configures the module: no `+++`, no `AT+WSSID`, no `AT+RELD`. The module's Wi-Fi
  settings live in the module and are set through its own web page.
- It sends nothing on its own except the replies and, in the test mode, `AT+`.
- It does not check the module's firmware version or status.

## The module's AT commands

Tried on one inverter with a throw-away console (December 2026). The module answers the AT command
set of Hi-Flying serial-to-Wi-Fi modules (HF-LPx, also sold as USR-WIFI232):

| Item | Seen |
|---|---|
| Command mode | `+++`, the module answers `a`, then `a`, the module answers `+ok`. `AT+ENTM` goes back to the normal (pass-through) mode. In pass-through mode every other byte, `AT+...` included, goes to the network, not to the module |
| Answers | `+ok=value` or `+ERR=code`, then an empty line (CR LF CR LF). `AT+` alone gives `+ERR=-2` |
| `AT+VER`, `AT+LVER` | `4.01.51`, `YZKJ-1.0` (the vendor's layer) |
| `AT+MID` | the module ID: a stored, writable identifier (set by `AT+WRMID`, "Write Module ID") that identifies the module to the portal; on a Solarman logger, its logger ID ([wifi-module.md](wifi-module.md)) |
| `AT+WMODE` | `STA`, `AP` or `APSTA`: only `AP` and `APSTA` open the module's own access point |
| `AT+WAP`, `AT+WAKEY` | the own access point: `11BGN,name,Auto`; `WPA2PSK,AES,password` |
| `AT+WSSID`, `AT+WSKEY` | the router: name (`+ERR=-2` on the module tried), `WPA2PSK,AES,password` |
| `AT+WSLK` | `Disconnected`, or the router name and its MAC address |
| `AT+WANN`, `AT+LANN` | `DHCP,ip,mask,gateway`; `10.10.100.254,255.255.255.0` (the set-up page) |
| `AT+UART`, `AT+NETP` | `9600,8,1,None,NFC`; `TCP,Server,8899,...` (Solarman V5 port) |
| `AT+WEBU` | the login of the set-up page: `user,password` |
| `AT+H` | the list of commands |

The module was found in command mode: it answered `AT+VER` without `+++`. In command mode it does
not poll the inverter, so the Wi-Fi logo stayed away. `AT+ENTM` put it back. Later, with the
Wi-Fi Module screen below, the first read after every restart of the controller found the module
in command mode again; a second read found it in normal mode.

## Community Extras → Wi-Fi Module

The Community Edition reads the module (`gcc/port/ce_menu.c`, `CE_Wifi_*`):

- The read runs in Task10 (`CE_Wifi_Task10`, a `CE_MODIFIED` hook before `Uart0_RxFrame`), one
  step per 160 ms pass, about 4 s in all; meanwhile UART0 is not read as Modbus.
- Steps: `+++`; on `a` send `a` and wait for `+ok`; without `a` send `AT+`: an answer means the
  module is already in command mode. Then `AT+WSLK`, `WANN`, `WMODE`, `WAP`, `MID`, `VER`,
  `WAKEY`, `WSKEY`, `WEBU`, each waited for up to 1.9 s (the answers carry no command name: one
  that came later would be taken for the next). Always `AT+ENTM` at the end, also when the
  module was found in command mode, and when `a` came but `+ok` did not (the module may be in
  command mode then); sent a second time when the module does not confirm it.
- It reads only. A read that has started runs to its end also when the screen closes.
- `a` after `+++` counts only as the last byte received: a Modbus request of the module can
  contain that byte.
- Not in the factory test mode (DSP parameter 0x39 bit 7): Task10 then uses UART0 for its own
  test, and the screen says so.
- A password is everything after the leading fields (`WPA2PSK,AES,`), commas included.
- The passwords (`WAKEY`, `WSKEY`, `WEBU`) are shown only after the installer password and are
  not written anywhere.
- "seen 5 s ago" in the top line: the last Modbus request of the module that was answered
  (`CE_Wifi_PollSeen`, a hook in `Uart0_RxFrame`). "command mode fixed" there instead, for 10 s,
  when the read found the module in command mode.
- The router name comes from `AT+WSLK` (`name(MAC)`, cut before the last bracket: a name may hold
  one); `AT+WSSID` failed on the module tried.
- Characters the display font does not have are shown as their code in angle brackets:
  `my_net` is shown as `my<5F>net` (font: [storage_display.md](../firmware/docs/storage_display.md)).

The screen is *Wi-Fi Module → Module Details*, next to the settings below.

## Community Extras → Wi-Fi Module → Wi-Fi Link

"Cut the cord" (`CE_WfLink`, `CE_Wifi_Cut`, EEPROM 0x3E90 and 0x7E90), behind the installer
password, off by default. With the link cut:

- `CE_Wifi_Task10` takes every Task10 pass: it reads UART0 empty, notes the time ("Module heard
  ... ago" on the screen) and resets the frame assembly (`g_uart0RxState`). `Uart0_RxFrame` does
  not run, so no request is answered: nothing can be read or written, 0x0438 / 0x0439 included.
  The Wi-Fi logo goes after 30 s (`g_uart0ActivityTimer`).
- Nothing is sent: no Modbus reply, no Wi-Fi Module read (the screen says "Wi-Fi link is cut"), no
  factory-test `AT+` (`Uart0_AtPoll`).
- `Task06` clears `g_fwUpdatePending` instead of running `FwUpdate_Xmodem`, so a serial update
  started over RS485 does not start either (its file would come in on UART0). With Updates by Wi-Fi
  on, the RS485 write itself is answered as before; off, it is refused.
- A Module Details read that is still running (it goes on after its screen closes) would send its
  remaining queries: "Cut the Link" waits for its end and says "Reading the module: wait".
- Until `CE_Init` has read the setting the link counts as cut, so a cut link is not answered in
  the first moment after power-on either.

Not touched: RS485, the SD card update, the module's power (no GPIO for it is known). Sofar's boot
loader runs before this firmware and does not know this setting. v1 has no serial port code. v2 (the newer board, and
at least one older one) takes a file on UART0 only after the firmware has written the mark 0xA5, which it does not do with
the link cut ([bootloader.md](bootloader.md#the-update-over-the-serial-port)); it does switch on the UART0 receive
interrupt at every start ([a weak point](bootloader.md#a-weak-point-the-serial-port-during-the-erase)).

## Community Extras → Wi-Fi Module → Updates by Wi-Fi

Lets the app and the cloud read, but neither change settings nor start Sofar's serial update (`CE_WfUpd`, `CE_Wifi_UpdateAllowed`,
EEPROM 0x3EC0 and 0x7EC0), behind the installer password, **off by default**. Off:

- `Modbus_WriteHoldingReg` refuses 0x0438 and 0x0439 with exception 7, from RS485 and from the
  module alike: nothing is stored, `g_fwUpdatePending` is not set.
- `Task06` drops a pending update as it does with the link cut.
- `Uart0_HandleFrame` → `CE_Wifi_Dispatch` refuses every request of the module that would change something, with exception 7
  (no reply to a bad CRC or to address 0x88). It works with a list of what is allowed: the functions that only read (0x03, 0x04, 0x35, 0x37, 0x50,
  0x60..0x63), 0x02 (the clock), the clock read of 0x10, and 0x10 when every register is a passive-mode command (0x1211..0x122F without
  the stored remote timeout 0x1216 and the battery type 0x1218) or 0x1300 (read the battery modules). Refused are thus 0x01, 0x07, 0x13, 0x21, 0x30..0x34,
  0x36, 0x38, 0x40, 0x51 and all other registers of 0x10, the remote switch 0x1042 included. RS485 is not affected by this part.
- Before `CE_Init` has read the setting it counts as off.

On: Sofar's behaviour (above); the link cut still closes the path. The page says so ("Link cut:
blocked anyway").

Closed: the logger firmware's own reflash routine ([wifi-module.md](wifi-module.md)) needs the boot
loader to take a file, which v2 does only after the firmware wrote the mark 0xA5, so this setting
closes the only known way in.

Still open: boot loader v2 waits for a file on UART0 by itself when the mark is already in the
EEPROM (an update that did not end), and has the
[weak point](bootloader.md#a-weak-point-the-serial-port-during-the-erase) during an erase.

## What is not known

- The module's exact part number. The AT commands are those of Hi-Flying modules (see above); the
  vendor layer is `YZKJ`. The `4.01.51` version suggests the older HF-LPB100 / HF-A11 line; a later
  Solarman firmware read for reference is the newer RDA5981 LPBX300 family ([wifi-module.md](wifi-module.md)).
- What puts the module into command mode at a restart. The *mechanism* is now traced in the
  reference firmware: the work mode is a **persisted setting, not re-decided each boot**. It is one
  byte (`AT+TMODE`: `throughput` vs `cmd`) in a config block that lives in flash and is restored to
  RAM at start-up, so the module comes up in whatever mode was last *saved*; there is no
  "default to command mode on reset" in the firmware
  ([wifi-module.md](wifi-module.md#why-the-module-can-come-up-in-command-mode)). So a module that
  restarts into command mode had command mode saved. What sets it on the ME3000SP's module is still open: the
  Community Edition sends nothing on UART0 at start-up, and Sofar's factory test (`AT+`) does not
  send `+++`; the suspects are the saved byte itself or a provisioning step (Sofar's boot loader is
  ruled out on the inverter where this was seen: its v1 has no serial port code; v2, also found on one older board,
  only receives after a Modbus command). A one-line on-device check settles it: `AT+TMODE`
  reads the stored byte, and `AT+TMODE=throughput` would make it stick if the saved value is the
  cause. Either way, the `AT+ENTM` the Wi-Fi screen sends after every poll forces pass-through
  regardless.
- Which pins of the module carry UART0, and whether the controller can reset or power-cycle it
  (no GPIO for that has been found).

## Names in the source

| Name | Address (V3.60) | What it is |
|---|---|---|
| `Task10_Uart0` | 0x38D5C | the UART0 task |
| `Uart0_Setup` | 0x4EFB0 | 9600 8N1, callbacks, ring buffers |
| `Uart0_RxFrame` | 0x234FC | frame assembly |
| `Uart0_HandleFrame` | 0x4FC68 | dispatch and reply |
| `Modbus_SlaveDispatchFull` | 0x1CB98 | the function table |
| `Uart0_RxTimeoutTick` | 0x4FC40 | gap timeout, from TIMER1 |
| `Uart0Timeout_Reinit`, `Timeout_Tick` | 0x50902, 0x58EC0 | 10-minute re-init |
| `Uart0_AtPoll`, `Uart0_SendAt` | 0x4FCB4, 0x4FDBC | factory test |
| `FwUpdate_Xmodem`, `xmodemReceive` | 0x59264, 0x59040 | update path |
| `k_iconWifi` | 0x63FDA | the status line icon |
| `g_uart0ActivityTimer` | 0x2007C188 | icon timer |
| `g_uart0SilentPolls` | 0x2007C1FF | factory test counter |
| `g_uart0Ring`, `g_uart0RxBuf`, `g_uart0TxBuf` | 0x2007E4F8, 0x2007E708, 0x2007E79E | buffers |
| `g_uart0TxIntStat` | 0x2007C1FA | transmit state of the NXP ring code |
| `g_fwUpdateReq`, `g_fwUpdatePending` | 0x2007E154, 0x2007E15C | update request |
