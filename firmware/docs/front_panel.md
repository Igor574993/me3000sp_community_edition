# Front panel: keys and LEDs

## Keys (`src\app\keys.c`, `key_process.c`, `task05_keys.c`, `timer_irq.c`)
| Code | Key | Pin (g_keyPinsAlt = 0) | Pin (g_keyPinsAlt != 0) |
|---|---|---|---|
| 1 | Back | P0.25 | P1.20 |
| 2 | OK | P0.24 | P1.19 |
| 4 | Up | P0.26 | P1.21 |
| 8 | Down | P0.23 | P1.18 |

`g_keyPinsAlt` (`0x2007C06B`) selects between two board variants. A key counts as pressed when
its pin reads high.

Flow:
1. `TIMER0_IRQHandler` -> `Key_TimerIsr` (`0x4DE1C`) reads the four pins every timer tick and
   calls `Key_Process` (`0x25700`).
2. `Key_Process` builds the key bits. A new combination is accepted after 3 identical ticks (it
   keeps the "largest" code while keys are added). The event is sent **on release**: code in
   `g_keyEvent` (`0x2007C0A0`), `OSSemPost(g_semTask05)`.
   - Holding a single key for more than 20 ticks forces a release, so the key auto-repeats.
   - Back+OK held: `g_keyHoldCnt` counts up to 250. With >= 200 and then Up, `Key_HoldAction`
     clears `g_wdtFeedEnable` (`0x10000000`): the watchdog is no longer fed and the controller
     restarts. The software update and the Community Edition's Reboot Device restart the same
     way.
3. `Task05_Keys` (`0x3810C`) copies the event to `g_key` (`0x2007C0A1`).
   - **Back+OK together (code 3) selects the next display language** (`g_language`
     `0x2007C0EA`, 0..9, saved to EEPROM 0x1A and 0x401A by `Language_Save`) and then acts as Back.
   - Keys 1/2/4/8 wake Task06.
4. Task06 calls the handler for the key from the selected line of the current list:
   `g_menu[g_menuSel]` (`0x100008C8`, 20 bytes per line: +0 OK, +4 Back, +8 Up, +0xC Down,
   +0x10 text). `Menu_Nop` (`0x56EAC`, `bx lr`) is the "do nothing" handler. Screens install
   their handlers when they open; `Menu_Back` is the usual Back handler (see menu.md).

## LEDs (matched: `src\app\task11_leds.c`)
`Task11_Indicators` (`0x384C4`) runs each time Task08 posts `g_semTask11` (150 ticks). Each LED has
a mode: 1 off (FIOCLR), 2 blink (toggle each run), 3 on (FIOSET).

| Inverter state (`0x100014D6` +0) | LED P0.8 | LED P0.22 | LED P0.9 |
|---|---|---|---|
| 0 | blink | blink | off |
| 1 | blink | off | off |
| 2 | on | off | off |
| 3 | off | blink | off |
| 4 | off | on | off |
| 5 | on | on | off |
| 6, 7 | off | off | on |
| other | off | off | off |

LED P0.9 is the **fault LED**. It is also forced on when any of these is non-zero: the fault
words at `0x100014D6` +2..+0xA, bits 1..3 of +0x42, `+0x46 & 0xFF5F`, `g_bms+0x2A`, or when
`g_sysFlags.b0.dspReady` is clear (the DSPs have not reported ready). In state 0 the code keeps the two blinking LEDs in phase. The
states are 0 Wait, 1 Check (charge), 2 Charge, 3 Check (discharge), 4 Discharge, 5 EPS,
6 Fault, 7 Permanent fault (the texts of the home screen).
