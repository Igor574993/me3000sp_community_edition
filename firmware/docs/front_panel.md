# Front panel: keys and LEDs

## Keys (matched: `src\app\keys.c`, `task05_keys.c`, `timer_irq.c`; `Key_Process` in `wip\`)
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
     clears the byte at `0x10000000` (hidden function, not identified).
3. `Task05_Keys` (`0x3810C`) copies the event to `g_key` (`0x2007C0A1`).
   - **Back+OK together (code 3) selects the next display language** (`g_language`
     `0x2007C0EA`, 0..9, saved to EEPROM 0x1A and 0x401A by `Language_Save`) and then acts as Back.
   - Keys 1/2/4/8 wake Task06.
4. Task06 calls the handler for the key from the current menu level:
   `g_menu[level]` (`0x100008C8`, 20 bytes per level: +0 OK, +4 Back, +8 Up, +0xC Down, +0x10 ?).
   `0x56EAC` (`bx lr`) is the "do nothing" handler. Screens install their handlers when they
   open; for example `FUN_000258ac` is the common Back handler (menu level - 1, screen timeout
   6000 ticks).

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
words at `0x100014D6` +2..+0xA, bits 1..3 of +0x42, `+0x46 & 0xFF5F`, `g_bms+0x2A`, or when bit 5 of
`g_sysFlags` byte 0 is clear. In state 0 the code keeps the two blinking LEDs in phase. The
state names (wait / check / charge / discharge / EPS / fault) are a guess from the patterns;
compare with the manual's LED table.
