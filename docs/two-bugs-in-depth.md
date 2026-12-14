# Two bugs of Sofar's firmware, in depth

Two faults of the original firmware bother owners of the ME3000SP more than any other: the
**dark, shifted picture** on some inverters after an update to Sofar's 3.x, and **RS485 that
goes silent** until the inverter is restarted. Both are fixed in the Community Edition. This
page explains what went wrong in the code and what was changed, for people who want to check
it or learn from it.

Both have the same root: the code is correct when you read it line by line, and wrong only
because of *when* something else happens. That is also why neither showed up in any
comparison of screens, registers or frames.

| | Short version |
|---|---|
| [The dark, shifted picture](#the-dark-shifted-picture) | a pin is read a few microseconds too early, and the wrong LCD panel is assumed. It shows on the older inverter, most likely because its boot loader leaves that pin low |
| [RS485 silent until a restart](#rs485-silent-until-a-restart) | an interrupt between a read and a write switches the bus driver back on; and the task scheduler could lose a task |

## The dark, shifted picture

**What you see.** With Sofar's 3.x firmware the screen of the older inverter (Wi-Fi built in) can be almost black: the
text can only be read from a steep angle, sits about a third of the screen to the right, and
its right part is cut off. The inverter itself works.

**The two screen setups.** Sofar's firmware knows two ways to set up the LCD panel, called v1
and v2 in this project. Sofar's menus show *Hardware Version V1.00* whatever the panel. The
firmware chooses at start-up by one pin, P0.6, which is also the panel's read line: low means
v2, high v1. (Both revisions of the inverter seen so far use v1, although their screens look
different: [hardware.md](hardware.md#two-revisions-of-the-inverter). Which panel needs v2 is not
known.) **The choice came with Sofar's 3.00:** 2.90 sets up every panel as v1 and cannot show this fault;
3.00, 3.60 and 3.64 all choose. The result decides how the panel is set up
(`LCD_InitController`, `firmware/src/app/lcd_init.c`):

| | v1 (old) | v2 (new) |
|---|---|---|
| `g_lcdPanelType` | 0 | 1 |
| first column of the picture (`g_lcdColOffset`, in units of 3 pixels) | 0 | 24, that is 72 pixels |
| contrast voltage | 0x118 | 0x137 |
| bias | 2 | 3 |

A v1 panel that is set up as v2 gets the picture 72 pixels to the right and a contrast
voltage that is too high: the dark, shifted picture.

**The fault.** `Gpio_Init` switches P0.6 to input, sets up some fifty other pins, and reads it:

```c
LPC_GPIO0->FIODIR &= ~0x40;        /* P0.6: input */
/* ... the other pins: about 3 microseconds ... */
if (LPC_GPIO0->FIOPIN & 0x40)
	g_lcdPanelType = 0;            /* high: the old screen, v1 */
else
	g_lcdPanelType = 1;            /* low: the new screen, v2 */
LPC_GPIO0->FIODIR |= 0x40;         /* output again, for the panel */
```

On an inverter that uses v1 nothing drives that line high. Only the weak pull-up inside the controller
raises it, against everything that hangs on the line, and that takes longer than 3
microseconds. The pin is read while it is still low, and a v1 panel is taken for a v2 panel.
A panel that needs v2 holds the line low anyway, so the fault cannot show there. Whether an inverter
with v1 shows it depends on the state of the line before the read. **So far it was seen only on the older
board:** of two inverters with Sofar's 3.x, the older revision (Wi-Fi module inside) got the dark
picture, the newer one (Wi-Fi stick port) never, although both use v1.

**Why only the older board: most likely the boot loader.** The two inverters seen carry different boot loaders,
v1 on the older one and v2 on the newer one ([bootloader.md](bootloader.md); at least one older board has v2,
which by this reasoning should not show the dark picture: not tested), and they leave P0.6 in different states when they start the
application after power-on or a watchdog reset (read from both, and checked by running both on a PC):

- **Older board:** its pin set-up makes P0.6 an output and never sets it, so it **drives the line
  low**, the reset level. The application switches it to input 3 microseconds before the read. The
  line has to rise from zero, with the controller's own pull-up only (a weak current, tens of
  kilo-ohms, against tens of picofarads of cable and panel).
- **Newer board:** P0.6 is never touched. It has been an input with the pull-up on since the reset,
  long before the read, and the line is already high.

So two things have to come together: Sofar's application reads too early (the fault, on both boards),
and the older boot loader has just held the line low (the trigger). It is not proven on the inverters:
a stronger pull-up on the newer board, or a panel that is powered earlier, would give the same picture.

**A way to check it.** Sofar's daily restart and its link watchdog jump to the boot loader without a
reset. The application has left P0.6 as an output at high then, and neither boot loader changes that
(checked on a PC as well). The line is already high at the read, so an older inverter with Sofar's 3.x
should show a *normal* picture after such a restart, and the dark one again after the next power-on. If
you have seen the picture change by itself like that, please report it.

The 50 ms wait of the Community Edition covers all of these cases.

**The fix** is a pause before the read (`firmware/src/nxp/gpio_init.c`):

```c
for (i = 0; i < 50; i++)           /* CE_MODIFIED: let the line settle first */
	Delay1ms();
if (LPC_GPIO0->FIOPIN & 0x40)
	g_lcdPanelType = LCDPANEL_OLD_V1;
else
	g_lcdPanelType = LCDPANEL_NEW_V2;
```

The first fixed build waited 10 ms, which was enough on the inverter it was found on; 50 ms
leaves room for other boards and costs nothing at start-up. *Community Extras → Build
Information* shows the result on its line *Screen setup*, "v1" or "v2" (up to CE 1.6 "HW
sub-revision v1 (old)" or "v2 (new)"), and Modbus register 0x1264 holds it (0 or 1).

**Why it was hard to find.** The first Community Edition build reproduced Sofar's image
faithfully, so it had the fault too. Every check passed: the screens in the emulator, the
register writes, the comparison with the original. An emulated pin has its level at once; it
has no rise time. The fault was found by flashing an older inverter and looking at it. It is
the reason the page on [verification](verification.md#what-is-not-proven) says that the
emulator is not the device.

## RS485 silent until a restart

**What you see.** A few times a year the inverter stops answering on its RS485 port. A logger
or controller gets no reply any more. Everything else works: display, keys, battery, grid.
Only switching the inverter off and on brings RS485 back.

Two faults of the original firmware lead there. Both were reproduced in the emulator, on
Sofar's V3.60 image, by putting the interrupts into the order that is needed. Both are fixed,
and a guard below them catches the state itself.

### How the port works

RS485 is half duplex: one pair of wires, and a device either drives it or listens. The inverter
drives it while pin P2.13 (driver enable) is high, and hears nothing in that time.
`Uart3_Send` sets the pin and puts the reply into a ring buffer; the transmit interrupt sends
the bytes and switches the driver off after the last one (`firmware/src/app/uart_ring.c`):

```c
uint32_t Uart3_Send(...)                    /* the task that answers a request */
{
	LPC_GPIO2->FIOSET |= 1 << 13;           /* driver on (the original's statement) */
	/* ... reply into the ring, start the transmitter ... */
}

void Uart3_IntTransmit(void)                /* transmit interrupt */
{
	/* ... next bytes from the ring ... */
	if (__BUF_IS_EMPTY(rb.tx_head, rb.tx_tail)) {
		/* ... */
		LPC_GPIO2->FIOCLR |= 1 << 13;       /* last byte is out: driver off, listen again */
	}
}
```

Nothing else ever switches the driver off. That is fine as long as every "on" is followed by
the end of a transmission.

### First fault: the driver is switched on again

`FIOSET` is a register made for setting pins: every 1 bit written sets that pin, every 0 bit
is ignored. Reading it gives the output state of the whole port. The original writes it with
`|=` everywhere, also where the link to the DSPs sets its own pin P2.10, about twice a second:

```c
LPC_GPIO2->FIOSET |= 1 << 10;
```

In C that is one statement. For the processor it is three steps, and Sofar's V3.60 image
has them like this (`ILink_Exchange`, 0x3EE8C):

```
ldr  r0, [r0, #0x58]     ; read port 2: every pin that is high now, P2.13 too during a reply
orr  r0, r0, #0x400      ; add P2.10
ldr  r1, =0x2009C000
str  r0, [r1, #0x58]     ; write it all back: sets P2.10 and every pin that was high at the read
```

An interrupt can come between the read and the write. If it is the transmit interrupt that
ends a reply, this happens:

```
task (DSP link)                      transmit interrupt (RS485)
---------------                      --------------------------
read port 2    -> P2.13 is high
                                     last byte is out
                                     P2.13 low: driver off
add P2.10
write port 2   -> P2.13 high again
```

Now the driver is on with nothing to send. The inverter holds the bus and hears no request;
without a request it sends no reply; without a reply there is no end of a transmission, which
is the only thing that would switch the driver off. RS485 is dead until a restart, and nothing
else in the inverter notices.

The window is three instructions wide, about 35 nanoseconds, and it must be met by the one
interrupt that ends a reply. That makes it rare. As a rough estimate, with a reply about
once a second it comes to the order of one to a few times a year; five to seven times a
year were reported from one inverter. The same held for P2.4, the driver enable of the
battery's RS485 port.

**The fix** is to write the register the way it is meant to be written, with the bit alone:

```c
LPC_GPIO2->FIOSET = 1 << 10;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
```

No read, so nothing that can be out of date. All 24 statements of this kind on port 2 outside
the start-up were changed, `FIOCLR` as well. The pins end up exactly as before: the output
levels of all ports and the frames to the DSPs are identical to the build before the change.

### Second fault: the scheduler could lose a task

The firmware runs on the real-time kernel uC/OS-II, version 2.52. When an interrupt ends, the
kernel looks for the most urgent task that is ready, and if that is not the running one, it
asks for a task switch. On this processor the switch is not done at once but a moment later,
in a separate handler (PendSV), which takes the task to switch to from two variables:
`OSPrioHighRdy` (its priority) and `OSTCBHighRdy` (its control block).

The original `OSIntExit` (`firmware/src/ucos2/ucos_ii.c`) wrote the first always and the
second only when it asked for a switch:

```c
OSPrioHighRdy = <highest priority that is ready>;
if (OSPrioHighRdy != OSPrioCur) {
	OSTCBHighRdy = OSTCBPrioTbl[OSPrioHighRdy];
	OSIntCtxSw();                           /* ask for PendSV */
}
```

One interrupt at a time, that is correct. Two interrupts before PendSV gets to run are not:

```
Task07 (RS485) has just put itself to sleep and is about to give up the processor.

interrupt A ends:   most urgent ready task is Task10
                    OSPrioHighRdy = 10, OSTCBHighRdy = Task10, PendSV asked for
interrupt B:        wakes Task07 (the timer does that every 160 ms)
interrupt B ends:   most urgent ready task is Task07, which is the running one
                    OSPrioHighRdy = 7, no switch needed: OSTCBHighRdy stays Task10
PendSV runs:        switches to priority 7 with the control block of Task10
```

From here on the kernel believes that priority 7 is running, but the code that runs is
Task10's. Task07 itself is never resumed: it counts as running. The tasks below it starve,
because "priority 7" never sleeps. In the emulator, on V3.60: no RS485 reply any more, no
restart. A key press (the key task has a higher priority) gets Task07 back, but can leave the
task that ran in its place lost for good.

**The fix** is one statement moved, so that the pair is always written together:

```c
OSPrioHighRdy = <highest priority that is ready>;
OSTCBHighRdy  = OSTCBPrioTbl[OSPrioHighRdy];        /* CE_MODIFIED: always, not only below */
if (OSPrioHighRdy != OSPrioCur) {
	OSIntCtxSw();
}
```

In the case above PendSV then switches from Task07 to Task07, which changes nothing. Later
versions of uC/OS-II have the assignment in this place.

### The net below: the RS485 bus guard

Both faults are closed at their cause. Because a port that is dead until a restart is a hard
thing to live with, there is a guard for the state itself (`firmware/gcc/port/ce_rs485.c`). The
RS485 task calls it every 160 ms before it looks for received bytes:

```c
if (!(LPC_GPIO2->FIOPIN & (1 << 13)) || UART_CheckBusy(LPC_UART3) == SET) {
	s_calls = 0;                 /* listening, or really sending: nothing wrong */
	return;
}
/* driver on, transmitter empty: stuck if it stays so, with the ring standing still */
if (++s_calls < CE_BUSGUARD_CALLS)
	return;
/* transmit side back to idle */
LPC_GPIO2->FIOCLR = 1 << 13;     /* listen again */
s_guardCount++;
```

Three calls in a row must see the driver on, the transmitter completely empty and the ring
buffer unmoved; then the bus is freed, after about half a second. It cannot cut a reply short:
while bytes go out the transmitter is never empty when a task looks. Each time it acts is
counted in Modbus register **0x1272** ([rs485-modbus.md](rs485-modbus.md#community-edition-registers)),
which is 0 in normal operation. A client that logs it shows whether an inverter was ever in
that state.

### How it was reproduced and tested

Neither fault can be provoked on an inverter on purpose. In the emulator the order of events
can be chosen:

| Experiment | Sofar V3.60, and the build before the fix | With the fix |
|---|---|---|
| transmit interrupt placed between the read and the write of `FIOSET \|=` | driver stays on, RS485 dead | there is no such read any more |
| interrupts A and B placed before the pending switch | scheduler out of step, RS485 task stands | nothing happens; placed 60 times in a row, every request answered |
| driver switched on by hand, or a transmit interrupt held back | dead | free again within 0.5 s, 40 of 40 |
| 800 requests of seven kinds at 9600 to 115200 baud | | all answered correctly, the guard never acted |

The first three are part of the release tests (group `rs485dead` of
`firmware/tools/releasetest.py`), with Sofar's V3.60 as the control: a test only counts if it
finds the fault there.
