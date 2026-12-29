# ME3000SP firmware emulator

Runs the unmodified Sofar ME3000SP control-board firmware
(`..\reference\firmware_V360\ES3000firmware\ARM.bin`, V360) on an emulated NXP LPC1768
(Cortex-M3) and shows the front panel: 240x160 LCD, the 4 keys and the 3 LEDs. The DSP side of
the inverter and a Pylontech battery are simulated so the firmware believes it runs in a working
system. Pure Python 3 standard library (tkinter for the GUI), no packages to install.

```
python gui.py                 # front panel + simulation controls
python headless.py 15 --png out.png --keys "back,ok"   # no GUI, prints state, saves the LCD; exit code 1 on a CPU fault
python selftest.py            # end-to-end checks (~1 min)
python sd_experiments.py      # SD card faults / corruption vs. the firmware (~15 min on 2 cores)
```
`gui.py` and `headless.py` take the image given with `--image`; `gui.py` else the last one used. Without that they load
`firmware/ARM.bin` next to the scripts (the emulator package of a release has it), else V3.60 from `../reference`.

The GUI keeps emulated time in step with wall time (selectable speed). The inverter's own
settings EEPROM is persisted in `eeprom.bin` next to the scripts; delete it (or use "Factory
reset") to get the first-boot setup wizard again. The settings a real inverter keeps in its power
board (the DSPs: battery parameters with the Discharge Depth, and others) are in `eeprom.bin.dsp`; the
GUI only, `headless.py` and the tests start without them.

**GUI settings** (firmware file, EEPROM and SD image paths, card inserted / fault mode, all plant
and battery sliders and switches, the battery's module table, speed, window position) are saved to `settings.json` on every
change and on exit, and restored at start. Command-line options (`--image`, `--eeprom`, `--sd`,
`--speed`) override them for one run. Delete `settings.json` to go back to the defaults.

**Firmware:** "Load firmware..." picks another ARM application image (linked at 0x18000, e.g. an
`ARM.bin` from another firmware package). It is checked first (size, initial stack pointer in RAM,
reset vector inside the image). The function hooks are installed only where the code is byte-for-
byte the V360 code, so another version runs but may lose the EEPROM/RTC/LCD shortcuts, and the
live values in the GUI are read from V360 addresses.
A rebuilt image can bring its own symbol file: when `ARM.sym` lies next to the loaded `ARM.bin`
(lines `0xADDR name code|data`, written by `firmware/tools/gccbuild.py` / the CMake build), the hooks are
placed by function name in that image and traces show its names, so nothing has to sit at a V360
address (the "plain" GCC layout runs like the "islands" one). A Community Edition image after CE 4.2 needs its `ARM.sym` (it is in the
emulator package): without it the emulated EEPROM, clock chip and display do not work.
"Recent ▾" next to it lists the last 10 images loaded (newest first, kept in settings.json as
`recent_firmware`; missing files are greyed out; "Clear list" empties it). The file dialog opens in
the folder of the current image.

The tabs on the right get scroll bars when the window is too small for them; the mouse wheel scrolls a tab (with Shift:
sideways) and never changes a value. The divider between the front panel and the tabs can be dragged; a double click puts it back.

Keyboard: arrows = Up/Down, Enter = OK, Esc/Backspace = Back. Holding Esc+Enter is Back+OK,
which the firmware uses to switch the display language. Mouse: press and hold the panel buttons.

## How it works

| File | What |
|---|---|
| `emu/cpu.py` | ARMv7-M Thumb-2 interpreter. Each address is decoded once into a Python closure and cached (flash is read-only). Full integer Cortex-M3 instruction set incl. IT blocks, TBB/TBH, LDRD/STRD, UDIV/SDIV, bit-field ops, MSR/MRS. Exception entry/return per ARMv7-M (8-word frame, EXC_RETURN, MSP/PSP, BASEPRI/PRIMASK); unprivileged thread mode as on the chip (CPS and writes of the masks do nothing, reads of them give 0). About 1 M instructions/s. |
| `emu/memory.py` | Memory map: flash (image at 0x18000, behind the bootloader), SRAM 0x10000000 and 0x2007C000, bit-band aliases, peripherals dispatched per 16 KB block. |
| `emu/periph.py` | SYSCON (PLL lock etc.), GPIO, 4 UARTs (16550 style, one RX interrupt per byte), CAN controller, TIMER0-3 (match/reset/interrupt), ADC, SSP0 with the SD card (real SPI byte timing), WDT (a broken feed sequence, e.g. an interrupt's feed between 0xAA and 0x55, resets at once), and the system control space: NVIC with priorities, SCB (ICSR/PendSV, VTOR, SHPR), SysTick (STCALIB 0x000F423F); an access to it from an unprivileged task faults, as on the chip. Core clock 96 MHz, OS tick 10 ms. |
| `emu/blocks.py` | The fast execution: hot code translated into Python functions ([How it gets its speed](#how-it-gets-its-speed)). |
| `emu/hostclock.py` | The host clock, or the fixed start of `ME3K_FIXED_CLOCK`. |
| `emu/sdcard.py` | SD card in SPI mode (CMD0/8/55/41/58/59/16/9/17/24, SDHC), backed by a raw image file; FAT16 formatter, read-only FAT reader (list/export), card fault modes and file-system damage. |
| `emu/machine.py` | Board wiring, scheduler (runs the CPU until the next timed event, then services devices and takes interrupts), idle skipping, real-time pacing, function-level hooks. |
| `emu/lcd.py` | ST7586S-style controller as the firmware drives it (0x2A/0x2B window, 0x2C write, 3 pixels per byte). |
| `emu/dsp.py` | DSP stub on UART1 + a small PV/battery/grid power-flow model. |
| `emu/bms.py` | Pylontech battery: CAN broadcaster on CAN2 and RS485 responder on UART2. |
| `gui.py` | tkinter front panel, sliders for the simulation, live firmware/Modbus values, log. |

The firmware's own uC/OS-II kernel runs as is (9 tasks, context switches through `SVC 0` and
PendSV). When the idle task runs, emulated time jumps to the next timer event, so the board idles
at almost no host CPU cost.

### Hooked firmware functions
A few routines are replaced by Python at their entry address (addresses from the RE project's
`firmware\config\symbols.txt`; listed in `emu/machine.py`, dict `A`):

| Function | Why |
|---|---|
| `Eeprom_ReadRaw`, `Eeprom_WritePage`, fill (`0x2238C`), verify (`0x22588`) | the 24C256 settings EEPROM is bit-banged I2C; the hooks read/write a 32 KB array saved to `eeprom.bin` |
| `Rtc_ReadRegs`, `Rtc_WriteRegs` | bit-banged DS1307-style RTC (I2C 0xD0); host clock at start-up + emulated seconds, a "Set Time" stores an offset (`eeprom.bin.rtc`). Its 1 Hz output reaches EINT2 (P2.12) at every whole second while the oscillator runs, and wakes the firmware's once-a-second task; `Machine.rtc_sqw = False` takes it away (the firmware then reports a clock fault) |
| `LCD_WriteCmd`, `LCD_WriteData` | the LCD bus is bit-banged over 11 GPIO pins; the hooks feed the controller model directly |
| `SoftDelay`, delay `0x1D0CE` | busy-wait loops; the hooks just advance emulated time |

The SD card is not hooked: the firmware's own driver (ALIENTEK MMC_SD.c on SSP0) and FatFs R0.13a
talk to the card model byte by byte.

Everything else - menus, settings, the internal-link protocol code, Modbus, BMS logic,
UART/CAN drivers, timers, the RTOS - is the original machine code.

## DSP stub (internal link, UART1 9600 8N1)
Frame layout from the matched code in `firmware\src\app\ilink_*.c` and `ILink_Exchange`:
`55 AA 01 len day cmd data... sum16`, answer `01 n cmd ... sum16`.

| cmd | answer |
|---|---|
| 0x10 hello | 0x2F bytes, `[0x2C] = 0x55` (link up); DSP versions = the loaded image's version text twice ("V360"; "V364" for the Community Edition; the ARM compares them with its own version; a mismatch lights the fault LED) |
| 0x20 realtime poll | 0x8A bytes: state, 5 fault words, grid V/A/Hz, battery W/V/A/SOC/temp, grid/load/PV power, temperatures, 8 energy counters. They become Modbus registers 0x200.. and the home screen. |
| 0x60 read param / 0x06 write param | stored per parameter id (0x39 bit 7 is the "*" flag on the home screen) |
| 0x40, 0x80..0x84 | ack (0x84 is answered as 0x83, as the firmware expects) |
| 0x50 | clears the energy counters, ack |

The eight "today" energy counters (0.01 kWh; battery discharge, battery charge, bought, sold, generation,
load, two unused) behave like the real DSP's: saved every `model.energy_save_s` seconds (900, an
estimate), read back from that copy at every hello (what was counted since is lost), cleared when
the day byte of a frame differs from the stored day. The hello reply carries the reloaded values.
| 0xB2 | passive/remote commands, logged, no answer; 6 changes capacity and over-voltage protection in the RAM copy of parameter 0x3B, 4 too with `pcc_overrun` (off; not proven on an inverter) |

The power model follows the **energy-manager command** the ARM sends in every realtime poll
(`g_dspCmdMode` in frame byte 8 bits 3:2, set-points in the rotating block: charge W
`g_dspChargePowerW`, discharge W `g_dspDischargePowerW`, auto offset `g_dspPowerOffsetW`),
whatever work mode produced it (Auto, Time of use, Timing, Passive, Peak shaving):

| command | stub |
|---|---|
| 1 standby | battery 0 W, state 0 ("Standby") - e.g. Passive mode without a remote command |
| 2 discharge | battery discharges at the commanded W (within the BMS limits), state 4 |
| 3 charge | battery charges at the commanded W (from the grid if PV is short), state 2 |
| 0 auto | battery takes PV - load - offset (offset sign is an assumption), state 2/4 |

At 0 W (a limit of 0 A from the battery, a cell protection or Pause) the state at first stays that
of the direction it is told to run: 4 while it should discharge, else 2. Then the stub does what the
real master DSP does (read from Sofar's DSP firmware V3.60, see
[firmware/docs/dsp.md](../firmware/docs/dsp.md)):

- **Charging refused** (alert bit 6 of register 0x22B): when the SOC the controller sends is 100,
  or the battery voltage is at or above the over-voltage protection of the battery parameters, or
  the charge limit is 0 A while it should charge. Cleared below SOC 96, 1.5 V under that voltage
  and with a limit above 0 A.
- **Discharging refused** (bit 7): below the min discharge voltage the controller sends, at an SOC
  of 100 minus the off-grid discharge depth or less, or with a discharge limit of 0 A while it
  should discharge.
- A refused direction gives state 0 (Standby). Bits 4 and 5 report the direction that is asked and
  allowed.
- The current limits are scaled as in the DSP (charge x 253/256, discharge x 247/256).

The delays are the DSP's (`refuse_set_s` 5 s, `refuse_dis_set_s` 50 s, `refuse_clear_s` 0.4 s in
`emu/dsp.py`): it counts passes of its 20 ms main loop. The voltage and depth rules apply once
the controller has written the battery parameters (parameter 0x3B); a real DSP has them in its
EEPROM.

PV is the value of the slider on the DSP/plant tab (without the GUI, `headless.py` and the tests: a
curve over the day unless fixed), the grid takes the rest. In Auto mode the battery takes PV
minus house load, within the limits from the battery and the firmware and 3000 W at most; the
"Now:" lines on the DSP/plant and Pylontech tabs show these values live. Every settings tab has
"Restore defaults" (the SD card tab: the card behaviour only). The state can be forced
and fault words injected.

**Grid protection** is the DSP's job (it measures the grid; the ARM only turns the bits of fault
word 1 into events: bit0 GridOVP, bit1 GridUVP, bit2 GridOFP, bit3 GridUFP). The stub trips at
> 264.5 V, < 184 V, > 51.5 Hz, < 47.5 Hz (generic values - the real limits are country
parameters, not modelled), reports state 6 Fault with the bit set and stops PV/battery. Once the
grid is back in range it reports state 1 "Check" for 60 s, then runs again. Switch it off with
"DSP grid protection" on the DSP/plant tab. The plant model runs on emulated time. Passive commands sent over RS485 (Modbus FC 0x42) go through the
firmware's own code into this command (checked: charge 1500 W / discharge 1200 W / standby).
The Live data tab shows the work mode and the current command to the DSP.

## Pylontech battery stub
* **CAN** (CAN2, 500 kbit/s), every second: 0x351 (charge voltage, charge/discharge current
  limits), 0x355 (SOC/SOH), 0x356 (voltage/current/temperature), 0x359 (alarms, module count,
  "PN"), 0x35C, 0x35E "PYLON", 0x373 (lowest / highest cell voltage and temperature; Sofar's
  firmware ignores it, the Community Edition shows and uses it), 0x374..0x377 (the module of the
  lowest / highest cell and temperature), 0x379 (installed capacity). The firmware auto-detects the
  battery type from 0x35E/0x359 (blank EEPROM -> type 1 Pylontech).
* **The stack, one row per module** (Pylontech battery tab): the number of rows is the number of
  modules (**+ Add** copies the selected row, **Remove**, 1..16; **2 x US5000** and **Mixed 7**, the
  release tests' stack, set the whole table). Each row: model (US2000 50 Ah, US3000 74 Ah, US5000
  100 Ah), SOC, temperature, lowest / highest cell (mV; *auto* = from the module's SOC), a
  **condition** and whether it answers the module requests. Select one or more rows and edit them
  in the fields below the table (Enter or leaving a field applies it to all selected).
  Conditions: OK, Charging off, Discharging off, Both off, Offline, the protections (over / under
  voltage and temperature, charge / discharge over current), two alarms, a fault with an error
  code; each sets the module's status, MOSFET flags and error code together.
  **Everything the battery sends comes from the rows**, as a V2.3 master derives it: the module
  count (0x359), the capacity (0x379, all modules), the SOC (0x355, capacity-weighted over the
  online modules), lowest / highest cell and temperature (0x373) and the module that holds each
  (0x374..0x377, the lowest number on a tie), the 0x359 protection / alarm bits (OR of the
  modules; an offline module sets "internal communication fail"), the 0x372 counts (online,
  blocking charge, blocking discharge, offline; a module with both MOSFETs off counts as offline),
  each module's reply to 0x4000000 (an offline module is still in it, flagged offline) and the
  RS485 answer at its address (an offline module does not answer; 0x92 shares the limits among
  the modules that take that direction). With every module offline the battery is silent.
  Current goes only to the modules whose MOSFET for that direction is on and that are not full
  (charging) or empty (discharging), shared by capacity, so a module with charging off stays
  behind; when no module takes a direction, 0x351 sends 0 A for it and 0x35C clears its enable
  bit. The slider **SOC, all modules** sets every module to its value; otherwise it follows the
  stack SOC. The line "Battery sends" under the buttons shows the derived values.
  Buttons for all modules: **All normal** (condition OK, cells auto, all answer, 25 C, the SOC
  evened out; also what *Restore defaults* does, the rows stay), **Every module a fault** (each
  module another status bit, the offline flag, a MOSFET off or an error code in turn, shown as
  "Fault N: ..."), **Cold
  2 C**, **Hot 55 C** (they hold charging only with Cell Temp Protection switched on, off by
  default). For the selected modules: **High cell** (the max limit + 50 mV: blocks
  charging), **Low cell** (the min limit - 50 mV: blocks discharging), **Cells from SOC**. The
  limits are read from the running Community Edition (defaults 3550 / 3155 mV otherwise); the
  protections must be on (the default). A block is released 30 minutes after the
  cell is back 100 mV inside its limit.
  The table is saved in `settings.json` ("stack") with the SOC as it is, and kept over a reboot,
  a restart and a factory reset of the emulator. An older `settings.json` is taken over once
  (modules, mixed stack, SOC, temperature, newer firmware).
* **Per-module requests**: the battery answers the 29-bit requests 0x4000000 (4 frames per
  module) and 0x5000000 (serial numbers) as a US5000 V2.3 master does, for the Community
  Edition's *Per-Module Details*. `PylonCan.module_requests` lists the requests the inverter sent.
* **Battery** (Pylontech battery tab): *Pylontech V2.3* (the default) sends V2.3's frames, the cycle
  count in 0x355, the version in 0x35E, 0x379 and the module counts **0x372** (Module State);
  *Pylontech, older firmware* none of them; *EcoWorthy 314 Ah (Pace BMS 2.10)* see below. Each
  type keeps its own table.
* **EcoWorthy 314 Ah** (`emu/pace.py`, `Battery.pace_packs`): behaves as the battery's firmware does
  (read from its decompiled firmware, P21887 V130 2.10), so the Community Edition can be tested
  against it. One row per pack (EW314, 314 Ah, 16 cells, at most 15); row 1 is the master (DIP
  address 1), the only one that talks to the inverter.
  - **CAN**: one frame every 200 ms, 0x359, 0x351, 0x355, 0x356, 0x35C, 0x35E, 0x373, 0x379 (a
    cycle of 1.6 s), all 8 bytes. Never 0x372, 0x374..0x377, 0x35A or module replies, and it
    **listens to nothing** (0x305 / 0x307 / 0x4000000 change nothing). 0x355: SOC (average), SOH
    always 100, no cycles; 0x356: the lowest pack voltage, the sum of the currents, the average
    temperature; 0x359: "pN", the packs on the link, protection / alarm bits **without over
    voltage or high voltage** (under voltage, temperatures, currents, fault only); 0x35E "PYLON" +
    3 spaces; 0x373 over all packs; 0x379 the sum of capacities.
  - **Limits** (0x351, the sliders are not used): 100 A charge / 150 A discharge per pack that may,
    half while a pack has a high-cell / high-pack / charge-current alarm (low / discharge-current
    for discharging), 0 when every pack blocks; 56.8 / 46.4 V. 0x35C: charge enable off when every
    pack blocks and, after that at an average SOC of 100 %, until it is below 96 %; discharge off
    below 10 % (lowest pack) until above 14 %; force-charge bits 5 (5..9 %) and 4 (9..13 %) or below
    46.4 V, cleared above 29 %.
  - **Protections from the pack's own values**: cell / pack over and under voltage, alarms and
    temperatures against the thresholds, with release values; the condition of the row is added
    to them (the table shows "+ cell_ov" etc. when the pack found one itself). The highest cell
    climbs steeply at the top of a charge, more with more current: charging at about 50 A trips
    the cell over-voltage protection near 97 %, a few amps reach 100 % without a trip (what Soft
    charge is for). Conditions by hand: Pace's protections and alarms, BMS fault, short circuit,
    *Not on the link* (a slave drops out: count, capacity and limits shrink; the master: silent).
  - **Sleep**: one pack with less than 0.5 A (and no RS485 host for 15 s, or with a fault) for 24 h
    of emulated time stops talking and its voltage is gone for the inverter (BMS communication
    fault) until **Press the battery button**; **Idle 24 h now** starts the last seconds of it; the
    checkbox is the battery's stored flag (on by default); "Idle 24 h now" says why it will not
    sleep (current, RS485, two packs). Two or more rows never sleep, even with every slave off the
    link (whether polling an absent slave keeps the master awake is not known). The
    timer runs on the battery's own clock; without power steps for 5 s (DSPs silent) it counts
    as no current. *Restore defaults* wakes it and clears its latches.
  - **RS485**: switched off when this type is chosen (the inverter would fall back to it and hide a
    lost CAN; back on Pylontech the setting it had there returns); on, it answers 0x42 at the
    pack's address (2 = row 1; a pack off the link is silent) with 16 cells and the capacities in
    3 bytes as Pylontech does above 65 Ah (how the Pace firmware fills them: not checked), and
    refuses 0x92 (RTN 4).
  - From EcoWorthy's PowerMega 314 manual: cell over-voltage protection 3.60 V (release 3.38 V),
    cell under-voltage release 2.95 V, battery over-voltage release 54.0 V, under-voltage release
    47.2 V, charge over-temperature 60 C (release 50 C).
    Assumed (the real values are in the battery's parameter page, not in its firmware file):
    `pace.PACE_PARAMS` - cell alarm 3.55 V, low alarm 2.90 V,
    protection 2.70 V, pack alarms 56.8 / 46.4 V, charge / discharge current alarm 110 / 160 A,
    temperatures. Simplified: protections act at once (the firmware waits 10 checks), none from
    current, no balancing.
* **Scripts** (the release tests, `headless.py`) set the stack-level values instead
  (`Battery.packs` None): `modules`, `soc`, `temp`, `cell_min_mv` / `cell_max_mv`, `module_caps`,
  `faults_all`, `silent_modules`, `answers_module_requests`, `firmware`, `module_counts` (None =
  all online, False = no 0x372), the `*_where` texts. `python stacktest.py` checks that they send
  the same frames as recorded in `stack_golden.json`, and checks the rows' derivation.
  `Battery.pace = True`: a Pace BMS on its PYLON protocol, as an EcoWorthy 48V 314Ah sends it
  (0x359 ending "pN", 0x355 padded with zeros, no 0x374..0x377, no module replies).
* **RS485** (UART2, 115200): answers CID2 0x42 (analog values, 15 cells / 5 temperatures) and 0x92
  (charge management) for modules at address 2.. . The firmware falls back to RS485 when CAN goes
  quiet (untick "Talks CAN" in the GUI; it switches after ~30 polling passes).

## What you see
First boot (blank EEPROM): "Set system time" -> country -> battery type (PYLON) -> Success.
Later boots: "System Initializing..." for a few seconds (the firmware's own countdown in Task09),
then the home screen with the power flow. Back opens the main menu (Enter Setting, Event List,
System Information, Software Update, Energy Statistic; a Community Edition image from 1.1 adds
Community Extras); Down on the home screen pages through the live values. LEDs (Task11 logic): P0.8 = Charge, P0.22 = Discharge, P0.9 = Fault (red); keys:
Back P0.25, OK P0.24, Up P0.26, Down P0.23 (shown under the buttons).

**Passwords** (shown in the GUI's password hint, read live from RAM): user `0001`
(`g_userPassword`, EEPROM 0x23, changeable), level 2 `0715` and level 3 `5170` (fixed, set at
start-up). The digits start blank: Up sets 0, 1, 2..., OK moves on only once the digit is set, so
0001 = Up OK Up OK Up OK Up Up OK.

**LCD backlight (P1.4, low = on):** 60 s after the last key the menu task returns to the home
screen and switches the backlight off (the GUI shows the LCD dimmed). The next key press only
switches it back on and is otherwise ignored - press again to act.

## SD card
The "SD card" tab inserts / ejects `sdcard.img` (created as a 64 MB FAT16 card on first insert; any
raw dump of a real card works too), lists and exports its files, sets a card fault mode and
damages the file system. Hot-plugging works the way the firmware does it: every ~10 s Task09 sends
CMD9; no answer sets status +0x46 bit 7 ("no card") and retries `SD_Init`. Task05 mounts at boot.

**Trying the update menu.** The buttons next to "Update card" make a card of their own (`update_card.img`) with the
running image as the update and insert it: *HEX and BIN*, *No HEX*, *No update files*, *No BIN*, *Empty HEX*,
*Empty BIN*. "Boot loader" chooses which of Sofar's boot loaders the firmware finds: *1.0*, *2.0* (three
builds of it, by their CRC) or *unknown*; a change restarts the board. Then *Software Update* (password 0715) →
*Update(This Inverter)*: a Community Edition from 1.8 on warns when the file this boot loader needs is not there.
The boot loader itself stays a stand-in: after the update the board only restarts.

What the firmware writes (V360): `EnergyLog_Tick` (Task08, once a second) writes the daily
CSV `/YYYY/Daily/YY-MM-DD_SF.csv` at minute%15 = 8 second 10, the monthly
`/YYYY/Monthly/YYYY-MM_SF.csv` at minute%15 = 10 second 20 and the yearly `/YYYY/YYYY_SF.CSV` at
minute%15 = 12 second 40 (each a fixed-width table: hour/day/month, pv, sell, buy, load, charge,
discharge). The event log `/YYYY/Event/Ev_YY-MM-DD.csv` is never written by V360: the guard at
the start of its writer is tested the wrong way round. A Community Edition image from 1.1
writes it when "SD Card Event Log" is switched on in Community Extras.

## RS485 client
The "RS485 client" tab simulates a controller on the inverter's Modbus port (RS485, UART3), the
way Sofar2mqtt or a similar client remote-controls it. **Connect** starts it, **Disconnect** stops it;
nothing is sent while it is disconnected.

- Every 5 s it reads registers 0x200..0x255 in one request (function 0x03) and shows run state,
  battery SOC, power, voltage, current, temperature and cycles, grid power / voltage / frequency,
  house load, PV power and energy of the day, inverter temperature (powers in 10 W steps, as the
  client scales them).
- Every 9 s the heartbeat (function 0x49, `22 01 22 02`), which keeps a Passive-mode command alive.
  Untick "Heartbeat" to see the inverter's remote timeout (command 0x104, 60 s by default) end it.
- Remote control (function 0x42): Standby, Auto, Charge / Discharge with a power of 0..3000 W. The
  answer is shown decoded: ACCEPT, INVALID_MODE (the work mode is not Passive; set it in the menu),
  BUSY with its reasons (CHARGE_EN, DISCH_EN, BAT_FULL, BAT_EMPTY, and with a Community Edition from
  1.4 BAT_CELL_HIGH / BAT_CELL_LOW while a cell protection blocks, BAT_PAUSED during Pause Battery
  Current), INVALID_DATA.
- **Pylontech modules** (Community Edition from 1.7): **Read modules** writes 1 to register
  0x1300, reads the state 0x1301 every second until the read has finished, then 0x1300..0x1307
  and the modules from 0x1500 (6 a request); **... with serial numbers** writes 2 and reads 0x1700
  too. One line a module: SOC, SOH, capacity, voltage, current, cells, temperatures, status, flags,
  error code, age, serial number ([rs485-modbus.md](../docs/rs485-modbus.md#pylontech-modules-per-module-data)).
- The frames it sends and receives are listed with the emulated time. The Modbus address (default
  1) is the inverter's (Communication settings). With Meter Control on, the port polls an energy
  meter instead and does not answer: the tab then says "no answer".

The logic is `emu/rs485client.py` (no GUI): `selftest.py` uses it as well.

## Wi-Fi module
The "Wi-Fi module" tab puts a stand-in for the inverter's Wi-Fi module on UART0 (9600 8N1): the
module built into older ME3000SP units or the plug-in stick of newer ones. Both are Hi-Flying
style serial-to-Wi-Fi modules with Solarman's firmware
([docs/wifi-module.md](../docs/wifi-module.md)). The choices are:

- **normal mode (polls the inverter)**, the default. It sends a Modbus read every 5 s (address
  1, function 0x03, registers 0x200..0x21F), as the logger does for the portal. The home screen
  shows the Wi-Fi logo, and the Community Edition's *Wi-Fi Module* screen says "seen .. s ago".
- **starts in command mode**: the module comes up in its command mode and does not poll, as the
  real module did after restarts. The *Wi-Fi Module* screen finds it with `AT+` ("command mode
  fixed") and puts it back with `AT+ENTM`.
- **off**: nothing on UART0, the state before this stand-in existed.

It answers `+++` with `a` and `a` with `+ok`, and the read-only queries with invented values
(router `EmuRouter`, IP 192.168.1.50, module ID `EMU0000001`, firmware `4.01.51`). Every answer
is `+ok=value` or `+ERR=code` followed by CR LF CR LF; `AT+` alone gives `+ERR=-2`. A set
(`AT+X=...`) changes nothing and is answered `+ERR=-1`, except `AT+TMODE=throughput` / `=cmd`,
the stored work mode that a restart of the module (**Restart the module**) comes back to. The
module keeps its mode over a restart of the control board, which it does not share. The tab
shows its mode, polls and answers, and the last commands. The stand-in sends no update command
(0x0438 / 0x0439): with *Updates by Wi-Fi* off (the default) the Community Edition would refuse
it anyway.

The logic is `emu/wifi.py` (no GUI); `headless.py --wifi pass|cmd` and the release test group
`wifi` use it too.

## Battery communication loss and the daily restart
* Untick "Battery connected" (or both CAN and RS485): the firmware counts failed BMS polling
  passes (~1 s each, toggling CAN <-> RS485 on the way). After 60 failures (~62 s) it sets status
  +0x46 bit 6, logs event 0x34 "LiBat_Com_Err" and lights the red LED. It also passes that status
  byte to the DSP. The stub then stops battery power and reports state 6 (Fault). The real DSPs
  do the same: the status bit becomes their fault ID52, and any fault bit puts the master DSP in
  state Fault (read from their firmware, [firmware/docs/dsp.md](../firmware/docs/dsp.md)).
* `DailyRestart_Check` (TIMER3, every 600 x 0.25 s = 150 s): once per day (flag in EEPROM
  0x130A, re-armed 00:00-00:04), if the state is 0 Wait, 6 Fault or 7 Permanent fault, the
  firmware writes 0x55 to EEPROM 0x2000/0x6000 and jumps to the bootloader. The emulator has a
  stand-in bootloader at flash 0 that restarts the board (EEPROM, RTC, battery and plant settings
  kept; "reboots" in the Live tab). `LinkWatchdog_Check` does the same if nothing is sent to the
  DSP for 240 x 0.25 s. (This is Sofar's firmware. The Community Edition from 1.4 on decides the
  same way, but a task saves the energy counters and these records before the jump.)
* Watchdog: once the firmware has enabled and fed it, the board restarts in the same way when
  no valid feed arrives within the time-out (1 s) or a feed sequence is broken. The firmware
  uses this to reboot: at the end of "Software Update", with the hidden key combination
  (Back+OK held, then Up) and for "Reboot Device" of the Community Edition it stops feeding.

## Limits
* Firmware updates from the SD card: the boot loader is a stand-in that only restarts the
  board, so a software update ("Update(PCS)") runs up to the restart and nothing is programmed. The simulated
  DSPs and battery do not answer the update protocols.
* The Wi-Fi module stand-in does not reach a network: nothing goes to a portal, and the
  inverter firmware update through the module (XMODEM) is not simulated. UART3 (RS485 Modbus slave) is not
  bridged to the outside: a script can feed request bytes (`m.uart[3].feed`) and read the
  replies (`m.modbus_tx`); bridging it to a TCP port would make the Modbus slave reachable
  from SofarCtrl-style tools.
* Timing is approximate (1 instruction = 1 cycle at 96 MHz; device register reads inside one
  scheduler slice see the slice start time).
* The DSP model is a stub: values are plausible, not a simulation of the power stage.

This directory only reads files from `..\firmware` (`config\symbols.txt`: symbol names for
traces) and `..\reference` (the V360 image); it does not modify them.

## How it gets its speed

The firmware's machine code is translated, block by block, into Python functions once a block has
started 16 times (`BlockCpu.hot` in `emu/blocks.py`; until then it is interpreted). Time in which the
processor only waits is skipped. The result is the same,
instruction for instruction, as that of the plain interpreter in `emu/cpu.py`. To run with the plain
interpreter (half as fast), set the environment variable `ME3K_INTERPRETER=1`. In the project's source,
`firmware/tools/lockstep.py` runs both side by side and compares them.

`ME3K_FIXED_CLOCK=<Unix seconds>` starts the emulated clock chip at that moment instead of the PC's
time (and the PV curve of the DSP model follows emulated time from it), so two runs see the same dates
and can be compared byte for byte (in the project's source, `firmware/tools/abcheck.py`). Unset (or
`host`), the PC's clock is used. The
project's tests (`releasetest.py`) set it to 15 June 2026 10:00 unless it is set already.

## Other firmware versions

The emulator speeds the firmware up by replacing eleven functions with host code ("hooks": the
idle loop, the busy-wait delays, the bit-banged EEPROM and clock chip access, the LCD bus
cycle). It knows where they are in V360. Another vendor version has them at other addresses, and
older versions organise the EEPROM routines differently. Without hooks such an image still
runs, but about 100 times slower than real time, which looks like a hang with an empty screen.

Where the hooks of an image come from:

| Source | File | Made by |
|---|---|---|
| a symbol file | `ARM.sym` next to `ARM.bin` | the firmware build (all symbols of a rebuilt image), or the emulator (`emu/hookfind.py`: just the hooked functions of another vendor version) |
| the V360 addresses | none | built in; used when the code there is the V360 code |

**GUI:** "Load firmware..." notices an image without hooks and asks: search the hooks now (a few
seconds; the result is stored as `ARM.sym` next to the image and reused from then on), run
slowly without hooks, or cancel.

**Command line:**

```
python headless.py 10 --image <ARM.bin> --make-hooks      search, store, then run
python -m emu.hookfind <ARM.bin> [--write]                only search (and store)
```

A generated `ARM.sym` is a short text file:

```
# ME3000SP emulator hooks, found by emu/hookfind.py
# image-sha256 aa962e54...
0x183D0 OSTaskIdleHook code
0x1C518 SoftDelay code
...
```

The `image-sha256` line ties it to its image: next to any other image it is ignored (and the
emulator says so). Deleting it is harmless; the emulator asks again. A symbol file written by a
firmware build has no such line; it is trusted as it is and never overwritten. The functions are
found by comparing with the V360 code in `../reference/firmware_V360`, and, where a version is
built differently, through the routines that call them (details at the top of
`emu/hookfind.py`). Tested with V290: every function found except the separate EEPROM verify
routine, which that version does not have.

### The emulator is a V360 emulator

Everything around the CPU was modelled from V360: the simulated DSPs (frames and their layout on
the internal link), the battery, the addresses of the live values. Opening an image of another
version shows a warning for that reason ("This image is V290, not V360 ..."; the command line
prints it too). What to expect from an older version:

- Screens, menus and the set-up wizard work: that is what such an image is useful for here.
- Values, operating states and faults may be wrong, because the internal link differs between
  firmware versions and the simulated DSPs answer the way V360 expects.
- One known difference is handled: the ARM firmware compares its own version text with the
  versions both DSPs report and shows "Softver. fault" when they differ. The simulated DSPs
  therefore report the version of the loaded image (read from the image), not a fixed "V360".
  V3.64 (and the Community Edition, which is built on it) has the same DSP link as V360 and
  gets no warning.
- Do not judge from the emulator how another version behaves on a real inverter.

The project's source, tools and checks start from the V360 image; the Community Edition is built
on V3.64, whose DSP link is the same. Other versions in
`../reference` are for comparison.

Limits: the live values in the GUI and the names in traces are V360 addresses, so for another
version they are meaningless; only the front panel (LCD, keys, LEDs) and the simulated DSP and
battery can be relied on. A version whose functions take other arguments would be found but
behave wrongly; none is known.
