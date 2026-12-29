/* SPDX-License-Identifier: 0BSD */
/* Menu additions of the Community Edition (GCC build only).
 *
 * - Main menu: a sixth line "Community Extras", and Up/Down wrap around (Up on the first line
 *   goes to the last one and the other way round). Hooked into Menu_Main and MainMenu_UpDown.
 * - "Community Extras" (CE_Extras): a list of functions the vendor's firmware does not have.
 *     Pause Battery Current: holds the battery current at 0 A.
 *     Easy Password Entry: Remember Password asks for the password once and stores it; every
 *        password screen then opens with it filled in (OK accepts, Back leaves, Up/Down start a
 *        new entry). Forget Password removes it.
 *     Pylontech Batteries: Stack Details (what the battery reports on CAN, also the lowest /
 *        highest cell voltage and temperature of frame 0x373, which the original ignores),
 *        Per-Module Details, Cell Volt protections, Cell Temp protections, Soft Charge settings,
 *        Low Battery Limits.
 *     SD Card Event Log, CAN 0x305 Values (CAN Monitor in a build with CE_CAN_MONITOR).
 *     Wi-Fi Module: Module Details, Wi-Fi Link, Updates by Wi-Fi.
 *     System Information: page 1 Build Information, page 2 Boot Loader, page 3 Restarts, page 4 RS485.
 *     Reboot Device (last line): asks for confirmation, then restarts the ARM controller.
 * - Work Mode Set: Timing Mode (three windows) and Run Once Mode.
 * firmware/docs/menu.md has the whole tree.
 */
#include <string.h>
#include "menu.h"
#include "ucos_ii.h"
#include "../version.h"
#include "me3k_enums.h"
#include "me3k/autotest.h"
#include "me3k/ce.h"
#include "me3k/modbus.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/util.h"
#include "me3k/lcd.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/battery.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/clock.h"
#include "me3k/os.h"
#include "me3k/fs.h"
#include "me3k/as_built.h"

#define MAIN_LINES_ORIG 5

static const char k_txtExtras[] = "Community Extras";

static void CE_Extras(void);
static void CE_PylMenu(void);            /* Community Extras -> Pylontech Batteries, below */
static uint8_t s_pwdAsking;              /* "Remember Password" is open: never fill in */

/* ---- list helpers (lists of up to 9 lines: one page) ---- */

static int MemCmp4(const uint8_t *a, const uint8_t *b)
{
	return a[0] != b[0] || a[1] != b[1] || a[2] != b[2] || a[3] != b[3];
}

static void CE_ListStep(void)
{
	switch (g_key)
	{
	case KEY_UP:
		g_menuSel = g_menuSel > 0 ? g_menuSel - 1 : g_menuLast;
		break;
	case KEY_DOWN:
		g_menuSel = g_menuSel < g_menuLast ? g_menuSel + 1 : 0;
		break;
	default:
		break;
	}
}

/* ---- main menu ---- */

void CE_MainMenu_Draw(void)
{
	uint8_t i;

	for (i = 0; i <= g_menuLast; i++)
		Menu_DrawLine(i + 1, i, i < MAIN_LINES_ORIG ? g_txtMainMenu[i][g_language] : k_txtExtras,
					  g_menuSel == i ? 1 : 0);
}

void CE_MainMenu_UpDown(void)
{
	CE_ListStep();
	CE_MainMenu_Draw();
}

static void CE_MainMenu_OkExtras(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);
	NAV_PUSH_SEL();
	g_menuSel = 0;
	CE_Extras();
}

/* called by Menu_Main after it has installed the five original lines */
void CE_MainMenu_Extend(void)
{
	g_menuLast = MAIN_LINES_ORIG;
	s_pwdAsking = 0;                         /* also after the menu time-out */
	g_menu[0].up = MainMenu_UpDown;                      /* wrap to the last line */
	g_menu[MAIN_LINES_ORIG - 1].down = MainMenu_UpDown;
	g_menu[MAIN_LINES_ORIG].back = Screen_Home;
	g_menu[MAIN_LINES_ORIG].ok = CE_MainMenu_OkExtras;
	g_menu[MAIN_LINES_ORIG].down = g_menu[MAIN_LINES_ORIG].up = MainMenu_UpDown;
}

/* ---- Reboot Device ---- */

static void CE_Reboot_Back(void)
{
	NAV_POP_SEL();
	CE_Extras();
}

/* Restart the same way the vendor's firmware does after "Software Update": save the energy
 * counters, then stop feeding the watchdog. The timer interrupt that feeds it then writes an
 * invalid feed sequence, which feeds nothing: the watchdog runs out and resets (a full chip
 * reset, the boot loader runs as after power-on).
 * In addition the EEPROM mutex is taken last and never given back, so the reset cannot fall
 * into an EEPROM write of another task. When it is not free within 2 s (a task holds it and
 * does not give it back), the saves are left out and the controller restarts anyway.
 * An update that still waits for its 45 s of running is ended first: who gets to this menu has a
 * firmware that runs, and boot loader 2.0 would otherwise install it again. */

static void CE_UpdMark_EndNow(void);

/* me3k/sys_flags.h; idx 0..3 (a literal: stateflags.py checks it against the mask). About 100 cycles, of
 * which about 60 (0.6 us) with the interrupts of priority 8 and lower masked. */
void SysFlags_Write(uint8_t idx, uint8_t mask, uint8_t bits)
{
	volatile uint8_t *p = (volatile uint8_t *)&g_sysFlags + (idx & 3);

	OS_ENTER_CRITICAL();
	*p = (uint8_t)((*p & ~mask) | (bits & mask));
	OS_EXIT_CRITICAL();
}

/* Reboot Device waits on locks with no time-out: the link to the DSPs (ILink_Exchange, while the battery is
 * brought to 0 A) and the EEPROM bus (Eeprom_WritePage and the other islands, in the saves). A task that holds
 * one for good would leave "Rebooting..." on the screen for ever, since TIMER3 keeps feeding the watchdog. So
 * the reboot sets a deadline and TIMER3 stops the feed when it runs out (CE_ResetDeadline_Check, as
 * Key_HoldAction does); the watchdog then resets when its time-out runs out (about a second), as in the branch
 * "restart without saving". Counted in TIMER3 calls, not OSTime: it runs out even if the tick stops. 45 s from
 * the start (the battery wait alone can take ~20 s), 10 s once the saves begin (normally the probe, at most
 * 2 s, the saves, about 0.5 s, and the final pend, at most 2 s). Not used by the daily restart: a Task09 that
 * hangs there has its own fallback. No update can start meanwhile: updates run in Task06, which is here.
 * Plain .bss: zero after every reset. */
#define CE_T3_PER_SEC 4                        /* TIMER3 runs Timer3_Jobs every 0.25 s */
static volatile uint16_t s_ceResetLeft;        /* TIMER3 calls until the feed stops; 0 = no deadline */

void CE_ResetDeadline_Check(void)
{
	uint16_t n = s_ceResetLeft;                  /* TIMER3 only: Task06 writes it, nothing cuts in here */

	if (n)
	{
		s_ceResetLeft = --n;
		if (!n)
		{
			CE_RESTART_NOTE(CE_RR_REBOOT);       /* "Last restart"; once, here and not before the saves: a
			                                      * crash during them keeps its own note */
			g_wdtFeedEnable = 0;                 /* no more feeds: the watchdog runs out (Key_HoldAction) */
		}
	}
}

static void CE_Reboot_Do(void)
{
	uint8_t err;
	uint8_t i;

	s_ceResetLeft = 45 * CE_T3_PER_SEC;          /* the deadline: see CE_ResetDeadline_Check */
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Rebooting...", 0);
	for (i = 0; i < 200 && g_energySaveBusy; i++)        /* let a running save finish (max 2 s) */
		OSTimeDly(1);
	CE_BatteryIdleBeforeReset(1, 5);
	s_ceResetLeft = 10 * CE_T3_PER_SEC;          /* the saves begin: 10 s from here */
	OSMutexPend(g_mtx0, 2 * OS_TICKS_PER_SEC, &err);   /* is the EEPROM bus free at all? */
	if (err == OS_NO_ERR)
	{
		OSMutexPost(g_mtx0);
		EnergyStats_StampAll();
		CE_UpdMark_EndNow();
		OSMutexPend(g_mtx0, 2 * OS_TICKS_PER_SEC, &err);   /* kept: no other task starts a write */
	}
	/* else a task has held it for 2 s: every EEPROM write here would wait for ever, and the
	 * device would never restart. Restart without saving. */
	CE_RESTART_NOTE(CE_RR_REBOOT);           /* "Last restart" */
	Key_HoldAction();
	for (;;)
		;
}

static void CE_Reboot_Ask(void)
{
	NAV_PUSH_SEL();
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CE_Reboot_Back;
	g_menu[0].ok = CE_Reboot_Do;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 2, "Reboot Device?", 0);
	if (CE_InEps())                          /* the DSPs go on alone while the controller restarts */
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "EPS operation is running:", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "the backup may drop out", 0);
	}
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "OK: reboot", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, "Back: cancel", 0);
}

/* ---- Sofar's daily restart, with the saving done by a task ----
 *
 * Sofar restarts the controller once a day (DailyRestart_Check, src/app/ee_misc.c: outside
 * 00:00..00:04, the first time the inverter is in Wait / Fault / Permanent fault; checked every
 * 150 s from the TIMER3 interrupt). The original does it inside that interrupt: it writes two
 * EEPROM records without the bus mutex (which cannot be taken in an interrupt) and jumps to the
 * boot loader, without saving the energy counters. Here the same decision only opens a request,
 * and the work is split:
 *
 *   TIMER3 interrupt, every 0.25 s            Task09_PeriodicJobs, once a second
 *   ---------------------------------         ------------------------------------------
 *   DailyRestart_Check decides:               CE_DailyRestart_Task sees the request:
 *     CE_DailyRestart_Request                   still Wait / Fault, no update? else cancel
 *       -> s_drState = REQUESTED                wait for an energy save under way (<= 2 s)
 *   CE_DailyRestart_Tick, while open:           EnergyStats_StampAll   (energy counters)
 *     REQUESTED:                                still requested? else return
 *       update started -> cancel                DailyRestart_SaveFlags (Sofar's records)
 *       40 s, no GO    -> Sofar's own steps,    take the EEPROM mutex (<= 2 s), then GO
 *                         then JumpToImage(0)   wait for the interrupt (<= 0.25 s):
 *     GO: still Wait / Fault, no update?          it jumps, or it refuses:
 *       yes -> JumpToImage(0)                     give the mutex back, clear and save the
 *       no  -> REFUSED                            done flag again, back to IDLE
 *
 * The last word is the interrupt's, as in the original, where the test and the jump are one
 * piece of an interrupt: no task can run between its test at GO and the jump. The task alone
 * cannot give that: the menu task has a higher priority and can start an update at any moment
 * while this one saves, and an update must never be cut off by this restart (the first version
 * set GO without asking again: "Start Update" pressed in the half second of the saving was
 * followed by the jump).
 *
 * Why the jump stays in the interrupt: JumpToImage is only "SP = vectors[0], PC = vectors[1]".
 * Sofar always calls it in handler mode on the main stack; from a task it would start the boot
 * loader in thread mode on the task's stack, which has never been tried.
 *
 * What can go wrong, and what happens then:
 *  - The inverter leaves Wait / Fault before the task runs (it starts charging): the task
 *    cancels; the interrupt decides again 150 s later, as the original would have.
 *  - An update starts, or the inverter leaves Wait / Fault, while the task saves: before the
 *    records are written the request is just dropped; after that the interrupt refuses GO and the
 *    task takes the done flag back (EEPROM too). Either way the decision is made again later.
 *  - The task never gets there or blocks (EEPROM bus or mutex stuck, task hanging): after
 *    DR_FALLBACK_CALLS (40 s) the interrupt does what the original does, under the original's
 *    conditions (no update, still Wait / Fault). A Task09 that hangs also stops the frames to
 *    the DSPs, so the 60 s link watchdog (LinkWatchdog_Check) restarts the controller at the
 *    latest 60 s after the hang began: when that comes first, the done flag is not saved and
 *    the daily restart comes once more that day.
 *  - The EEPROM mutex cannot be taken in 2 s: GO is set without it; the jump is then as safe as
 *    the original's.
 * Not covered (as in the original): an SD card write under way is cut off by the restart;
 * FatFs has no lock here.
 * Reboot Device (above) is a different path (watchdog reset from the key task, its own rules).
 *
 * The done flag is also written at midnight (re-armed in 00:00..00:04). The original does that
 * in the interrupt too, without the mutex, at the time of the day roll-over writes; here the
 * interrupt only clears the flag and asks for the save (CE_DailyRestart_SaveDoneLater), and
 * the task writes it. */
#define DR_IDLE      0
#define DR_REQUESTED 1
#define DR_GO        2                       /* the task has saved everything; the interrupt decides */
#define DR_REFUSED   3                       /* the interrupt did not jump; the task cleans up */
#define DR_FALLBACK_CALLS 160                /* TIMER3 calls (0.25 s): 40 s */


static volatile uint8_t s_drState;           /* DR_IDLE / DR_REQUESTED / DR_GO / DR_REFUSED */
static volatile uint8_t s_drCalls;           /* TIMER3 calls since the request */
static volatile uint8_t s_drSaveDone;        /* g_dailyRestartDone was changed in the interrupt: save it */

/* TIMER3 interrupt (DailyRestart_Check): the decision to restart has been made */
void CE_DailyRestart_Request(void)
{
	s_drCalls = 0;
	s_drState = DR_REQUESTED;
}

/* TIMER3 interrupt (DailyRestart_Check, 00:00..00:04): the done flag was cleared, the task saves it */
void CE_DailyRestart_SaveDoneLater(void)
{
	s_drSaveDone = 1;
}

/* TIMER3 interrupt, at the start of DailyRestart_Check: 1 while a request is open (it is served
 * here, no new decision is made), 0 otherwise. Does not return when it jumps. */
int CE_DailyRestart_Tick(void)
{
	switch (s_drState)
	{
	case DR_IDLE:
		return 0;
	case DR_GO:
		if (!DailyRestart_Held() && DailyRestart_StateOk())
		{
			CE_RESTART_NOTE(CE_RR_DAILY);        /* "Last restart" */
			JumpToImage(0);                      /* the task has saved everything */
		}
		s_drState = DR_REFUSED;                  /* an update started or no longer idle: no jump */
		return 1;
	case DR_REFUSED:
		return 1;                                /* until the task has taken the done flag back */
	default:
		break;
	}
	if (DailyRestart_Held())
	{
		s_drState = DR_IDLE;                     /* an update started: it restarts by itself */
		return 0;
	}
	if (++s_drCalls >= DR_FALLBACK_CALLS)
	{
		if (!DailyRestart_StateOk())
		{
			s_drState = DR_IDLE;                 /* not idle any more: decide again later */
			return 0;
		}
		DailyRestart_SaveFlags();                /* the task did not finish: the original's way */
		CE_RESTART_NOTE(CE_RR_DAILY);
		JumpToImage(0);
	}
	return 1;
}

/* Task09_PeriodicJobs, once a second (src/app/task09.c). Does not return when the interrupt jumps. */
void CE_DailyRestart_Task(void)
{
	uint8_t err;
	uint8_t i;

	if (s_drSaveDone)
	{
		s_drSaveDone = 0;                        /* first: a change after this point is saved next time */
		DailyRestartDone_Save();
	}
	if (s_drState != DR_REQUESTED)
		return;
	if (!DailyRestart_StateOk() || DailyRestart_Held())
	{
		s_drState = DR_IDLE;                     /* no longer idle, or an update: decide again later */
		return;
	}
	for (i = 0; i < 2 * OS_TICKS_PER_SEC && g_energySaveBusy; i++)   /* else blocks would be skipped */
		OSTimeDly(1);
	EnergyStats_StampAll();                      /* the five energy blocks, both copies */
	if (s_drState != DR_REQUESTED)
		return;                                  /* the interrupt dropped the request meanwhile (an update) */
	DailyRestart_SaveFlags();                    /* Sofar's records, now with the bus mutex */
	OSMutexPend(g_mtx0, 2 * OS_TICKS_PER_SEC, &err);   /* no other task starts an EEPROM write */
	s_drState = DR_GO;
	while (s_drState == DR_GO)
		OSTimeDly(1);                            /* the interrupt jumps within 0.25 s, or refuses */
	if (err == OS_NO_ERR)
		OSMutexPost(g_mtx0);
	g_dailyRestartDone = 0;                      /* refused: not done today after all */
	DailyRestartDone_Save();
	s_drState = DR_IDLE;
}

/* ---- The end of an update ----
 *
 * EEPROM 0x2000 tells the boot loader what to do: 0x55 = start the application, 0xAA = install from
 * the card. Boot loader 1.0 (v1) writes 0x55 itself; 2.0 (v2, all its builds) leaves it to the
 * application. Sofar's writes it within the first second; here it is written when the firmware has
 * run for 45 s (OSTime, counted from the start). A new firmware that hangs or restarts before that
 * leaves the update open, and 2.0 installs from the card again: a good file on the card repairs it.
 * It is only a test of being alive: the state of the DSPs does not matter.
 * Only with boot loader 2.0 (known by its CRC-32): any other one, also one this project has not seen
 * and that may want its answer soon, gets Sofar's way, 0x55 at once. And only for the mark 0xAA:
 * after an update over the serial port (0xA5) 2.0 erases the application at every start before it
 * waits for the file, so there a restart in the 45 s would cost a good firmware.
 *
 * Why 45 s: LinkWatchdog_Check restarts the controller after 60 s without a frame to the DSPs, and
 * none is sent while their ready pin P2.11 is low. With DSPs that stay dead (a DSP update that
 * failed) a longer time would never be reached, and 2.0 would install again every minute.
 * Any restart in that time installs again from the card in the slot, also from one put back after the
 * update: with an old ARM.bin there, the controller can be back on an old version next to the V3.64
 * DSPs, fault ID 94 (the likely cause of GitHub issue 5, not confirmed; the install steps switch the
 * inverter off to take the card out, and a card pushed in may reset the controller). So the home
 * screen counts the time down on row 1 (CE_UpdMark_Left): "Keep SD card in: 37 s".
 *
 * Sofar's daily restart looks for the first time after 150 s, so it does not meet an open update. */
#define UPDMARK_TICKS (45UL * OS_TICKS_PER_SEC)
/* Sofar's boot loaders by the CRC-32 of 0x00000..0x17FFF (docs/bootloader.md). Two behaviours, v1 and v2;
 * the board does not tell which one an inverter has (a v2 build came from an older board, issue #4). */
#define CE_BOOT_V1_CRC 0x5B677999UL          /* v1: ARM.hex only (read from an older board) */
#define CE_BOOT_V2_CRC 0x632F017EUL          /* v2: ARM.bin first (read from a newer board) */
#define CE_BOOT_V2_CRC_B 0xFFE9C95EUL        /* v2 compiled again (an older board, 2019) */
#define CE_BOOT_V2_CRC_C 0xE31D6B26UL        /* v2 compiled again (SD sectors read faster) */

/* CE_BootKind: how the boot loader behaves */
enum { BOOTKIND_UNKNOWN, BOOTKIND_V1, BOOTKIND_V2 };
static uint8_t CE_BootKind(uint32_t crc)
{
	if (crc == CE_BOOT_V1_CRC)
		return BOOTKIND_V1;
	if (crc == CE_BOOT_V2_CRC || crc == CE_BOOT_V2_CRC_B || crc == CE_BOOT_V2_CRC_C)
		return BOOTKIND_V2;
	return BOOTKIND_UNKNOWN;
}

static volatile uint8_t s_updOpen;           /* 1: an update is to be ended */
static volatile uint8_t s_updBusy;           /* CE_UpdMark_Step (Task09) is at work: see CE_UpdMark_New */
static volatile uint8_t s_updNew;            /* the mark of an update that was started since, 0 = none */

static uint32_t CE_BootCrc(void);            /* System Information, page 2 */

/* the seconds the open update has left (the home screen: "Keep SD card in: 37 s"), 0 = none open.
 * 1 from the 45 s until CE_UpdMark_Step (Task09, once a second) has written the mark: the line going
 * away is the go signal, it must not come before the mark is closed. */
static uint32_t CE_UpdMark_Left(void)
{
	uint32_t t = OSTime;

	if (!s_updOpen)
		return 0;
	if (t >= UPDMARK_TICKS)
		return 1;
	return (UPDMARK_TICKS - t + OS_TICKS_PER_SEC - 1) / OS_TICKS_PER_SEC;
}

static void CE_UpdMark_End(void)
{
	g_armUpdateFlag = ARMUPD_NONE;
	Eeprom_Write(&g_armUpdateFlag, EE_ARM_UPDATE, 1);
	Eeprom_Write(&g_armUpdateFlag, EE_ARM_UPDATE + EE_MIRROR, 1);
}

static uint8_t s_rrMark;                      /* the update mark at the start when it was not 0x55 (CE_Rr_Step) */
static volatile uint8_t s_ceInitDone;        /* CE_Init has run (Task06, after Settings_LoadAll) */
static uint16_t CE_Rr_Why(void);             /* why did it restart, further down */
static uint16_t CE_Rr_Before(void);

void CE_UpdMark_Open(void)
{
	s_rrMark = g_armUpdateFlag;
	if (g_armUpdateFlag == ARMUPD_CARD && CE_BootKind(CE_BootCrc()) == BOOTKIND_V2)
		s_updOpen = 1;
	else
		CE_UpdMark_End();
}

/* "Reboot Device" in the 45 s. g_armUpdateFlag and not s_updOpen: CE_UpdMark_Step (Task09, lower
 * priority) may stand between its two writes, and only sets the flag after them.
 * The restart by keys (Back + OK held, then Up; Key_Process) leaves the update open on purpose: it is
 * the way out of a new firmware whose menus do not work, and 2.0 then installs again. */
static void CE_UpdMark_EndNow(void)
{
	if (g_armUpdateFlag != ARMUPD_CARD || s_updNew)
		return;
	s_updOpen = 0;
	CE_UpdMark_End();
}

/* Task06, before an update writes its own mark (src/app/arm_update.c, fw_update.c).
 * CE_UpdMark_Step may have been interrupted in the middle of its 0x55 writes; after the update's
 * mark it would only run again once the watchdog feed has stopped (the update's SoftDelay is a busy
 * wait), and could put 0x55 back in the last moment before the reset: the update would not be
 * installed. So s_updOpen is cleared first (Step then starts no writes), and if Step is already
 * at work, it is let finish (at most 1 s: a Task09 that hangs must not stop an update). Step sets
 * s_updBusy before it reads s_updOpen: one of the two always sees the other. */
void CE_UpdMark_New(uint8_t mark)
{
	uint8_t i;

	s_updNew = mark;
	s_updOpen = 0;
	for (i = 0; i < OS_TICKS_PER_SEC && s_updBusy; i++)
		OSTimeDly(1);
}

void CE_UpdMark_Step(void)
{
	uint8_t v = ARMUPD_NONE;

	s_updBusy = 1;                           /* first: see CE_UpdMark_New */
	if (s_updOpen && OSTime >= UPDMARK_TICKS)
	{
		Eeprom_Write(&v, EE_ARM_UPDATE, 1);
		Eeprom_Write(&v, EE_ARM_UPDATE + EE_MIRROR, 1);
		OS_ENTER_CRITICAL();                 /* no "Start Update" (Task06) between the test and the store */
		v = s_updNew;
		if (!v)
			g_armUpdateFlag = ARMUPD_NONE;
		OS_EXIT_CRITICAL();
		if (v)                               /* an update started during the writes: its mark again */
		{
			Eeprom_Write(&v, EE_ARM_UPDATE, 1);
			Eeprom_Write(&v, EE_ARM_UPDATE + EE_MIRROR, 1);
		}
		s_updOpen = 0;                       /* after the writes: the "Keep SD card in" line goes with it (CE_UpdMark_Left) */
	}
	s_updBusy = 0;
}

/* DailyRestart_SaveFlags (src/app/ee_misc.c): Sofar puts the mark back to 0x55 before its daily
 * restart, from an EEPROM read into g_armUpdateFlag. A "Start Update" (Task06) in the middle could
 * lose its mark: the update writes 0xAA from g_armUpdateFlag, the read could put 0x55 there, and the
 * 0x55 writes could come after the update's. Done like CE_UpdMark_Step instead: s_updBusy makes
 * CE_UpdMark_New wait, the read goes to a local, nothing is written once an update has started, and
 * an update started during the writes gets its mark again. Also from the timer interrupt
 * (CE_DailyRestart_Tick), where no task runs in between. */
void CE_UpdMark_Daily(void)
{
	uint8_t v = 0, mark, wrote = 0;

	s_updBusy = 1;                           /* first: see CE_UpdMark_New */
	Eeprom_Read(&v, EE_ARM_UPDATE, 1);
	if (v != ARMUPD_NONE && !s_updNew)
	{
		v = ARMUPD_NONE;
		Eeprom_Write(&v, EE_ARM_UPDATE, 1);
		Eeprom_Write(&v, EE_ARM_UPDATE + EE_MIRROR, 1);
		wrote = 1;
	}
	OS_ENTER_CRITICAL();                     /* no "Start Update" (Task06) between the test and the store */
	mark = s_updNew;
	if (!mark)
		g_armUpdateFlag = ARMUPD_NONE;
	OS_EXIT_CRITICAL();
	if (mark && wrote)                       /* an update started during the writes: its mark again */
	{
		Eeprom_Write(&mark, EE_ARM_UPDATE, 1);
		Eeprom_Write(&mark, EE_ARM_UPDATE + EE_MIRROR, 1);
	}
	s_updBusy = 0;
}

/* ---- Remember Password ----
 *
 * The password is kept in the EEPROM at CE_PWD_ADDR and, like the settings of the original,
 * a second time 0x4000 higher. Sofar's firmware does not use these addresses (its
 * EEPROM map is in firmware/docs/eeprom_map.md), so the record is simply ignored after a
 * downgrade. Record, 8 bytes:
 *   'C' 'E'  d0 d1 d2 d3  (sum of the digits) / 10, % 10
 * Note: whoever stands at the front panel can then pass every password screen. */
#define CE_PWD_ADDR 0x3E00


static uint8_t s_pwd[4];
enum { PWDST_NOT_READ, PWDST_NONE, PWDST_STORED };
static uint8_t s_pwdState;               /* PWDST_... */
static uint8_t s_pwdPrefilled;           /* the password screen shows the stored password */
static uint8_t s_pwdNoPrefill;           /* open the next password screen empty */

static int CE_Pwd_Decode(const uint8_t *r)
{
	uint8_t i, sum = 0;

	if (r[0] != 'C' || r[1] != 'E')
		return 0;
	for (i = 0; i < 4; i++)
	{
		if (r[2 + i] > 9)
			return 0;
		sum += r[2 + i];
	}
	return r[6] == sum / 10 && r[7] == sum % 10;
}

/* a Community Edition record: written to both copies, the second 0x4000 above the first (as Sofar's
 * settings); the loaders take the first copy that reads back with a good check */
static void CE_Rec_Save(const void *r, uint16_t addr, uint16_t len)
{
	Eeprom_Write(r, addr, len);
	Eeprom_Write(r, (uint16_t)(addr + EE_MIRROR), len);
}

static void CE_Pwd_Load(void)
{
	uint8_t r[8];
	uint8_t i, k;

	if (s_pwdState)
		return;
	s_pwdState = PWDST_NONE;
	for (k = 0; k < 2; k++)
		if (Eeprom_Read(r, CE_PWD_ADDR + k * EE_MIRROR, 8) == 0 && CE_Pwd_Decode(r))
		{
			for (i = 0; i < 4; i++)
				s_pwd[i] = r[2 + i];
			s_pwdState = PWDST_STORED;
			return;
		}
}

static void CE_Pwd_Save(int store)
{
	uint8_t r[8] = {0};
	uint8_t i, sum = 0;

	if (store)
	{
		r[0] = 'C';
		r[1] = 'E';
		for (i = 0; i < 4; i++)
		{
			r[2 + i] = s_pwd[i];
			sum += s_pwd[i];
		}
		r[6] = sum / 10;
		r[7] = sum % 10;
	}
	CE_Rec_Save(r, CE_PWD_ADDR, 8);
	s_pwdState = store ? PWDST_STORED : PWDST_NONE;
}

/* Hook in Menu_Password, after it has blanked the four digits and before it draws them */
void CE_Pwd_Prefill(void)
{
	uint8_t i;

	s_pwdPrefilled = 0;
	if (s_pwdNoPrefill || s_pwdAsking)
		return;
	CE_Pwd_Load();
	if (s_pwdState != PWDST_STORED)
		return;
	for (i = 0; i < 4; i++)
		g_pwdDigits[i] = g_pwdShown[i] = s_pwd[i];
	g_menuSel = 3;                           /* on the last digit: OK checks the password */
	s_pwdPrefilled = 1;
}

/* Hook in Password_Back: 1 = the stored password is shown, leave the screen (the original
 * would start the entry again, which would fill it in again) */
int CE_Pwd_BackLeaves(void)
{
	if (!s_pwdPrefilled)
		return 0;
	s_pwdPrefilled = 0;
	return 1;
}

/* Hook in Password_DigitUp / Password_DigitDown: the first Up/Down on a filled-in password
 * starts an empty entry at the first digit (the key then counts there as usual) */
void CE_Pwd_EditKey(void)
{
	if (!s_pwdPrefilled)
		return;
	s_pwdNoPrefill = 1;
	Menu_Password();
	s_pwdNoPrefill = 0;
}

static void CE_Msg(const char *text)
{
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = g_menu[0].ok = Menu_Back;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, text, 0);
}

/* the password screen accepted the entry: keep it */
static void CE_Pwd_Store(void)
{
	uint8_t i;

	for (i = 0; i < 4; i++)
		s_pwd[i] = g_pwdDigits[i];
	CE_Pwd_Save(1);
	CE_Msg("Password saved");
}

static void CE_Pwd_Remember(void)
{
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = g_menuLast = 0;
	Msg_InputPassword();
	g_pwdCancelScreen = Menu_Back;
	g_pwdOkScreen = CE_Pwd_Store;
	s_pwdAsking = 1;                         /* ask, do not show the old one */
	Menu_Password();
}

static void CE_Pwd_Forget(void)
{
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	CE_Pwd_Load();
	if (s_pwdState == PWDST_STORED)
	{
		CE_Pwd_Save(0);
		CE_Msg("Password removed");
	}
	else
		CE_Msg("No password stored");
}

/* ---- lists of the Community Edition: one page, texts in g_menu[].text ---- */

typedef struct { const char *text; Fn_t ok; } CeItem_t;

static void CE_List_Draw(void)
{
	uint8_t i;

	for (i = 0; i <= g_menuLast; i++)
		Menu_DrawLine(i + 1, i, g_menu[i].text, g_menuSel == i ? 1 : 0);
}

static void CE_List_UpDown(void)
{
	CE_ListStep();
	CE_List_Draw();
}

/* install and draw a list; self is the screen function (Menu_Back returns to it) */
static void CE_List_Show(Fn_t self, const CeItem_t *items, uint8_t n, Fn_t back)
{
	uint8_t i;

	g_curScreen = self;
	s_pwdAsking = 0;
	g_menuLast = n - 1;
	for (i = 0; i < n; i++)
	{
		g_menu[i].text = items[i].text;
		g_menu[i].back = back;
		g_menu[i].ok = items[i].ok;
		g_menu[i].down = g_menu[i].up = CE_List_UpDown;
	}
	LCD_Clear();
	CE_List_Draw();
}

/* ---- Easy Password Entry ---- */

static void CE_PwdMenu_Back(void)
{
	NAV_POP_SEL();
	CE_Extras();
}

static void CE_PwdMenu(void)
{
	static const CeItem_t items[] = {
		{ "Remember Password", CE_Pwd_Remember },
		{ "Forget Password", CE_Pwd_Forget },
	};

	CE_List_Show(CE_PwdMenu, items, sizeof items / sizeof items[0], CE_PwdMenu_Back);
	CE_Pwd_Load();                           /* status line below the list */
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, s_pwdState == PWDST_STORED ? "Password is remembered" : "No password remembered", 0);
}

static void CE_PwdMenu_Open(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	CE_PwdMenu();
}

/* ---- Stack Details (Pylontech Batteries) ----
 *
 * The battery broadcasts these frames on CAN2 (little-endian words). The original firmware
 * uses 0x351, 0x355, 0x356, 0x359 and 0x35E and drops the others. Layouts as in
 * github.com/ArminJo/JK-BMSToPylontechCAN (Pylontech_CAN.h):
 *   0x351  charge voltage 0.1 V, charge current limit 0.1 A, discharge current limit 0.1 A,
 *          discharge voltage 0.1 V
 *   0x355  SOC %, SOH %; bytes 4..5 the modules' average cycle count, 6..7 the number of
 *          cells (Pylontech V2.3; older battery firmware sends only 4 bytes)
 *   0x356  voltage 0.01 V, current 0.1 A (signed), temperature 0.1 deg C (signed)
 *   0x359  error bits (bytes 0, 1), warning bits (bytes 2, 3), module count, 'P', 'N'
 *   0x35C  bit 7 charge enable, 6 discharge enable, 5 force charge I, 4 force charge II,
 *          3 full charge request
 *   0x35E  "PYLON", then bytes 5..6 the battery's firmware version (02 03 = 2.3); older
 *          battery firmware sends three blanks there
 *   0x35F  bytes 4..5 capacity in Ah (extension, not every battery)
 *   0x373  lowest cell mV, highest cell mV, lowest / highest cell temperature in kelvin
 *   0x374 / 0x375  text: the module that holds the lowest / highest cell (not the cell). A single
 *          US2000C sends "0101" in both (probably stack 01, module 01); a 7-module stack "0105"
 *   0x376 / 0x377  text as 0x374: the module that holds the lowest / highest cell temperature
 *   0x379  bytes 0..1 capacity in Ah (extension, not every battery)
 *   0x372  module counts, 16 bits each: online (a MOSFET on), blocking charge (charge MOSFET off,
 *          or offline), blocking discharge (the same), offline (seen - online: also a module with
 *          both MOSFETs off); Pylontech's extended set, not every battery (Module State)
 * A value whose frame has not arrived is shown as "--".
 * The bits of 0x35C: PYL35C_*, me3k/battery.h. */
#define KELVIN_0C   273                      /* 0 C in the battery's cell temperatures (K) */
enum { PF_351, PF_355, PF_356, PF_359, PF_35C, PF_35E, PF_35F, PF_373, PF_374, PF_375, PF_376, PF_377,
       PF_379, PF_372, PF_37A, PF_37B, PF_37C, PF_37D, PF_37E, PF_37F, PF_COUNT };
static const uint16_t k_pylIds[PF_COUNT] = {
	0x351, 0x355, 0x356, 0x359, 0x35C, 0x35E, 0x35F, 0x373, 0x374, 0x375, 0x376, 0x377, 0x379, 0x372,
	0x37A, 0x37B, 0x37C, 0x37D, 0x37E, 0x37F /* modules with an alarm, see CE_BatMsg_Module */
};

#define PYL_PAGES   4
#define PYL_PAGE_CELLS 1                     /* the cells page (Cycles in its row 8) */
#define PYL_STALE   (10UL * OS_TICKS_PER_SEC)  /* 10 s without a frame: no data */
#define PYL_COLS    26                       /* full characters per LCD line */

/* g_invStatus and g_bms seen as volatile: the compiler reads them from memory at
 * every use (this code waits for other tasks and interrupts to change them). Read whole members,
 * with a mask for a single bit (g_invStatusNow.armFaults.w & ARMFAULT_SD): a volatile bit-field
 * read is compiled differently. */
#define g_invStatusNow (*(const volatile InvStatus_t *)&g_invStatus)
#define g_bmsNow       (*(const volatile Bms_t *)&g_bms)


static volatile uint8_t s_pylData[PF_COUNT][8];   /* written by the CAN interrupt */
static volatile uint8_t s_pylLen[PF_COUNT];  /* its length (DLC, at least 1); 0 = not received since power-on */
static volatile uint32_t s_pylTick;          /* OSTime of the last frame */
static volatile uint32_t s_pyl351Tick;       /* OSTime of the last 0x351 (current limits) */
static volatile uint32_t s_pyl359Tick;       /* OSTime of the last 0x359 (protection bits, CE_BatMsg_Step) */
static volatile uint32_t s_pyl373Tick;       /* OSTime of the last 0x373 (cell voltages; CAN 0x305 Values) */
static volatile uint32_t s_pyl37FTick;       /* OSTime of the last 0x37F (the end of the modules with an alarm) */
static volatile uint32_t s_pyl372Tick;       /* OSTime of the last 0x372 (module counts, Module State) */
static volatile uint8_t s_pylAny;
/* the cell voltages that are shown, served and logged (CE_Cells_Get): a wider range than the protections'
 * (PROT_PLAUSIBLE_LO / HI) so that a cell outside it is still seen; zeros and the like are not */
#define CELLS_SHOW_LO 1500                   /* mV */
#define CELLS_SHOW_HI 5500
#define CE_CELLS_SHOW_OK(mn, mx) ((mn) >= CELLS_SHOW_LO && (mx) <= CELLS_SHOW_HI && (mn) <= (mx))
static volatile uint32_t s_cellShowTick;     /* OSTime of the last 0x373 that passes CE_CELLS_SHOW_OK */
static volatile uint8_t s_cellShowSeen;      /* set after the tick: one seen has a valid tick */

#define U16(b, i) ((uint16_t)((b)[i] | ((b)[(i) + 1] << 8)))
#define S16(b, i) ((int16_t)U16(b, i))

static void CE_Prot_OnCells(uint16_t minMv, uint16_t maxMv);
static void CE_Temp_OnCells(uint16_t minK, uint16_t maxK);   /* Cell Temp protections, further down */
static volatile uint8_t s_batMsgShow;        /* bit n: battery message n is on the screens */
static int CE_BatMsg_Line(char *line);       /* the battery's own protection messages, further down */
static void CE_BatMsg_Since(char *line, int n);

/* Soft charge (its chapter is further down): what the pages, the home screen and the registers use */
#define SOFT_HOLD_MIN 120                    /* Soft charge: minutes at the lowest level, at most */
static int CE_Soft_Resting(void);
static uint8_t CE_Soft_Phase(void);
static uint16_t CE_Soft_Limit(void);
static uint16_t CE_Soft_Target(void);
static uint16_t CE_Soft_TopMinutes(void);
static uint8_t CE_Soft_ResumeSoc(void);
static uint8_t CE_Soft_Reason(void);
static const char *CE_Soft_ReasonText(uint8_t why);
static void CE_Soft_Load(void);

/* Hook in BmsCan_OnRx (CAN interrupt): keep the last copy of the frames listed above */
void CE_Pyl_Record(uint32_t id, const uint8_t *d0, const uint8_t *d4, uint8_t len)
{
	uint8_t i, n, b[8];

	for (i = 0; i < PF_COUNT && k_pylIds[i] != id; i++)
		;
	if (i == PF_COUNT)
		return;
	b[0] = d0[0]; b[1] = d0[1]; b[2] = d0[2]; b[3] = d0[3];
	b[4] = d4[0]; b[5] = d4[1]; b[6] = d4[2]; b[7] = d4[3];
	if (len > 8)
		len = 8;
	for (n = len; n < 8; n++)                /* bytes the frame does not have read as 0 */
		b[n] = 0;
	for (n = 0; n < 8; n++)
		s_pylData[i][n] = b[n];
	s_pylLen[i] = len ? len : 1;
	s_pylTick = OSTime;
	s_pylAny = 1;
	if (i == PF_351)
		s_pyl351Tick = s_pylTick;
	if (i == PF_359)
		s_pyl359Tick = s_pylTick;
	if (i == PF_372)
		s_pyl372Tick = s_pylTick;
	if (i == PF_37F)
		s_pyl37FTick = s_pylTick;
	if (i == PF_373)
	{
		s_pyl373Tick = s_pylTick;
		if (CE_CELLS_SHOW_OK(U16(b, 0), U16(b, 2)))
		{
			s_cellShowTick = s_pylTick;
			s_cellShowSeen = 1;
		}
		CE_Prot_OnCells(U16(b, 0), U16(b, 2));
		CE_Temp_OnCells(U16(b, 4), U16(b, 6));
	}
}

/* one frame, read twice so that a frame arriving meanwhile cannot mix two messages */
static int CE_Pyl_Get(uint8_t f, uint8_t *b)
{
	uint8_t c[8];
	uint8_t i, again;

	for (i = 0; i < 8; i++)
		b[i] = 0;
	if (s_pylLen[f] == 0)
		return 0;
	do
	{
		for (i = 0; i < 8; i++)
			b[i] = s_pylData[f][i];
		for (i = 0; i < 8; i++)
			c[i] = s_pylData[f][i];
		again = 0;
		for (i = 0; i < 8; i++)
			if (b[i] != c[i])
				again = 1;
	} while (again);
	return 1;
}

/* 1 = a frame of the battery came in within PYL_STALE: CE_Pyl_Get keeps the last frames for ever,
 * so a reader without a test of its own (the Stack Details pages have one) asks this first */
static int CE_Pyl_Fresh(void)
{
	uint32_t tick = s_pylTick;               /* before OSTime: a frame arriving meanwhile cannot wrap the age */

	return s_pylAny && OSTime - tick <= PYL_STALE;
}

/* The master's two ID characters, 0x359 bytes 5..6 ("PN"; "pN" from a Pace BMS, as in an EcoWorthy
 * 48V 314Ah), in id[0..1]; 0 while not received or not a letter or digit (the
 * screen font has no glyph for most other characters) */
static int CE_Pyl_Id(uint8_t *id)
{
	uint8_t b[8], i;

	if (!CE_Pyl_Get(PF_359, b) || s_pylLen[PF_359] < 7)
		return 0;
	for (i = 5; i < 7; i++)
		if (!((b[i] >= '0' && b[i] <= '9') || (b[i] >= 'A' && b[i] <= 'Z') || (b[i] >= 'a' && b[i] <= 'z')))
			return 0;
	id[0] = b[5];
	id[1] = b[6];
	return 1;
}

static char *CE_Str(char *p, const char *s)
{
	while (*s)
		*p++ = *s++;
	return p;
}

/* Sofar's energy manager (EnergyMode_0, also the first step of Passive, Timing and the other modes)
 * charges a PYLON battery from the grid ("force charge") and blocks discharging when its voltage
 * is under 46.6 V or its SOC 15 % or less (Force charge at SOC, below). After a start both values read 0 until the DSPs and the
 * battery have reported, and the rule switched force charge on for up to a minute (its next pass):
 * seen on inverters after a restart, and every Passive command was answered BUSY meanwhile.
 * 1 = the values are in and the rule may run: the DSPs have reported a battery voltage, and the
 * battery its SOC (an SOC other than 0 seen since the start, or a CAN frame 0x355, whose 0 is a
 * real 0). Without an SOC a voltage under the rule's 46.6 V still counts: an empty battery that
 * does not report its SOC is still charged. After CE_PYL_VALUES_WAIT the rules run in any case, as
 * in the original: this only covers the start. Only for battery type PYLON (the callers' branches). */
#define CE_PYL_VALUES_WAIT (120UL * OS_TICKS_PER_SEC)
int CE_PylValuesIn(void)
{
	static uint8_t socSeen;
	uint8_t b[8];

	if (g_invStatus.soc != 0 || CE_Pyl_Get(PF_355, b))
		socSeen = 1;
	if (OSTime >= CE_PYL_VALUES_WAIT)
		return 1;
	return g_invStatus.battV != 0 && (socSeen || g_invStatus.battV < 466);
}

/* ---- Force charge at SOC: when Sofar's low-battery charge of a PYLON battery starts ----
 *
 * Sofar's rule (EnergyMode_0, once a minute, in every work mode except while a Time-of-use rule is active): below
 * 46.6 V or at 15 % SOC or less the battery is charged with 500 W, also from the grid, and discharging is blocked,
 * until the voltage is above 49.6 V or the SOC 19 %. Here the 15 % is a setting, s_fcSoc: 5 .. 15 %, 15 without a
 * stored choice, which is Sofar's rule unchanged. The charge ends FORCE_SOC_SPAN points higher.
 *
 * The voltage limits stay. A charge they started ends as Sofar's, at 49.6 V or 19 %, whatever the setting
 * (s_fcVolt): with 5 % and the battery at 12 %, a dip below 46.6 V under load would otherwise start a charge that
 * the next pass, a minute later, ends again (12 >= 9), and so on every minute. Up to 19 % is a lot of energy from the
 * grid for one dip, and in Passive every command is a pass: with a setting below 15 % the voltage has to stay low for
 * FORCE_VOLT_TIME first (CE_Force_VoltLow). The DSPs stop discharging by themselves at 47.0 V and more after 50 s.
 *
 * A battery that asks for the charge (0x35C) gets it up to 19 % too: a Pylontech asks from below 5 % to above 12 %.
 *
 * The Discharge Depth the menu offers goes with it (CE_Depth_Limit): discharging ends at least FORCE_DEPTH_GAP
 * points above the start of this charge, Sofar's distance (depth 80 %: 20 %, charge at 15 %). A depth beyond that makes
 * the battery go up and down between the two limits with energy from the grid. A stored depth may be
 * deeper (Sofar's remote access, another firmware): the setting's screen (CE_LowBat_*) says so and its OK lowers it,
 * and the controller's own rule stops at the maximum whatever is stored (CE_Depth_OnGrid; not in Peak Shaving, which has
 * no such rule).
 *
 * EEPROM, 8 bytes at CE_FCSOC_ADDR and 0x4000 higher: 'C' 'E'  SOC  0x42  0 0 0  0x42 + SOC. */
#define CE_FCSOC_ADDR   0x3ED0
#define CE_FCSOC_TAG    0x42
#define FORCE_SOC_LO    5                    /* a Pylontech stops discharging by itself below 6 % */
#define FORCE_SOC_ORIG  15                   /* Sofar's numbers */
#define FORCE_SOC_SPAN  4
#define FORCE_VOLT_ON   466                  /* 0.1 V */
#define FORCE_VOLT_OFF  496
#define FORCE_DEPTH_GAP 5
#define FORCE_POWER     500                  /* W, EnergyMode_0 */
#define FORCE_VOLT_TIME (55UL * OS_TICKS_PER_SEC)    /* after the DSPs' 50 s; two passes, a minute apart, are enough */
#define FORCE_VOLT_GAP  (100UL * OS_TICKS_PER_SEC)   /* no pass for longer: the old reading says nothing */
#define DEPTH_LIMIT     90                   /* Sofar's, for every other battery type */

static volatile uint8_t s_fcSoc = FORCE_SOC_ORIG;   /* the energy manager may run before CE_Init has read the record */
static volatile uint8_t s_fcVolt;            /* the running charge was (also) called for by the voltage */

static void CE_Force_Load(void)
{
	uint8_t r[8];
	uint8_t k;

	for (k = 0; k < 2; k++)
		if (Eeprom_Read(r, CE_FCSOC_ADDR + k * EE_MIRROR, 8) == 0 && r[0] == 'C' && r[1] == 'E'
			&& r[2] >= FORCE_SOC_LO && r[2] <= FORCE_SOC_ORIG && r[3] == CE_FCSOC_TAG && r[7] == CE_FCSOC_TAG + r[2])
		{
			s_fcSoc = r[2];
			return;
		}
}

/* the battery itself asks to be charged */
static int CE_Force_Asked(void)
{
	uint8_t b[8];

	return CE_Pyl_Fresh() && CE_Pyl_Get(PF_35C, b) && (b[0] & PYL35C_FORCE_ANY);
}

/* the SOC that ends the charge; never above Sofar's 19 % */
static uint8_t CE_Force_SocOff(void)
{
	return (uint8_t)((s_fcVolt || CE_Force_Asked() ? FORCE_SOC_ORIG : s_fcSoc) + FORCE_SOC_SPAN);
}

/* below 46.6 V: at once with 15 % (Sofar's rule), else when every pass of the last FORCE_VOLT_TIME said so */
static int CE_Force_VoltLow(uint16_t battV)
{
	static uint32_t since, last;
	static uint8_t low;
	uint32_t now = OSTime;

	if (battV >= FORCE_VOLT_ON)
	{
		low = 0;
		return 0;
	}
	if (!low || now - last > FORCE_VOLT_GAP)
		since = now;
	low = 1;
	last = now;
	return s_fcSoc == FORCE_SOC_ORIG || (int32_t)(now - since) >= (int32_t)FORCE_VOLT_TIME;
	/* signed: a pass of another task in between can have set since to a later tick */
}

int CE_Force_Rule(uint16_t battV, uint16_t soc)
{
	int on = (SYS_FLAGS_NOW.b2.byte & SYSF_B2_FORCED_CHARGE) != 0;
	int low = CE_Force_VoltLow(battV);

	if (!on || g_dspChargePowerW != FORCE_POWER)
		s_fcVolt = 0;                        /* no charge is on, or not this rule's (a Time-of-use rule's flag, taken over) */
	if (low)
		s_fcVolt = 1;
	if (low || soc <= s_fcSoc)
		return FORCERULE_START;
	if (on && battV < FORCE_VOLT_ON)
		return FORCERULE_KEEP;               /* low, but not for long enough yet: at least no end */
	if (battV > FORCE_VOLT_OFF || soc >= CE_Force_SocOff())
		return FORCERULE_END;
	return FORCERULE_KEEP;
}

static uint8_t CE_Force_DepthFor(uint8_t soc)
{
	return (uint8_t)(100 - FORCE_DEPTH_GAP - soc);
}

/* the deepest Discharge Depth of battery type type, % */
uint8_t CE_Depth_Limit(uint16_t type)
{
	return type == BATTYPE_PYLON && g_oemTrina != 1 ? CE_Force_DepthFor(s_fcSoc) : DEPTH_LIMIT;
}

/* the on-grid depth the controller's rule works with (EnergyMode_0): the stored one, for a PYLON battery at most what goes
 * with Force charge at SOC. The depth is stored in the DSPs, the setting in the controller: when they do not fit (Sofar's
 * remote access, another firmware in between, a lost record) the battery would go up and down with energy from the grid. */
uint16_t CE_Depth_OnGrid(void)
{
	uint16_t d = g_bmsNow.depthOnGrid;
	uint8_t max = CE_Force_DepthFor(s_fcSoc);

	return g_bmsNow.type == BATTYPE_PYLON && g_oemTrina != 1 && d > max ? max : d;
}

/* signed decimal with dec digits after the point (v is in units of 10^-dec) */
static char *CE_Dec(char *p, int32_t v, uint8_t dec)
{
	char tmp[12];
	uint32_t u;
	uint8_t n = 0;

	if (v < 0)
	{
		*p++ = '-';
		u = (uint32_t)-v;
	}
	else
		u = (uint32_t)v;
	do
	{
		tmp[n++] = (char)('0' + u % 10);
		u /= 10;
	} while (u || n <= dec);
	while (n)
	{
		if (n == dec)
			*p++ = '.';
		*p++ = tmp[--n];
	}
	return p;
}

/* the same, right-aligned in a field of width characters */
static char *CE_DecW(char *p, int32_t v, uint8_t dec, uint8_t width)
{
	char tmp[14];
	uint8_t n = (uint8_t)(CE_Dec(tmp, v, dec) - tmp), i;

	for (i = n; i < width; i++)
		*p++ = ' ';
	for (i = 0; i < n; i++)
		*p++ = tmp[i];
	return p;
}

/* The module counts of 0x372 (Module State, row 7 of Stack Details page 1), with the offline
 * modules taken out of the two blocking counts (Pylontech counts an offline module as blocking
 * both; clamped at 0, a module with both MOSFETs off may be in all three). 0 while the frame is
 * missing, older than PYL_STALE, or a count is larger than the stack (0x359 byte 4, the most
 * modules ever seen, else 16): such counts are not shown. */
static int CE_Pyl_Counts(uint16_t *on, uint16_t *chg, uint16_t *dis, uint16_t *off)
{
	uint8_t b[8], c[8];
	uint16_t lim = 16, bc, bd;
	uint32_t tick = s_pyl372Tick;            /* before OSTime: a frame arriving meanwhile cannot wrap the age */

	if (!CE_Pyl_Get(PF_372, b) || s_pylLen[PF_372] < 8 || OSTime - tick > PYL_STALE)
		return 0;
	if (CE_Pyl_Get(PF_359, c) && c[4])
		lim = c[4];
	*on = U16(b, 0);
	bc = U16(b, 2);
	bd = U16(b, 4);
	*off = U16(b, 6);
	if (*on > lim || bc > lim || bd > lim || *off > lim || *on + *off == 0)
		return 0;                            /* not counts of this stack (0xFFFF, all zero) */
	*chg = (uint16_t)(bc > *off ? bc - *off : 0);
	*dis = (uint16_t)(bd > *off ? bd - *off : 0);
	return 1;
}

/* The label / value pages (Stack Details 2..4): the label from column 0, the value with its
 * unit right-aligned at the end of the line. Blanks at the end of the value do not count. A
 * label that would touch the value is cut, so one blank always separates the two. */
static void CE_Row(uint8_t row, const char *label, const char *val, const char *unit)
{
	char line[PYL_COLS + 1];
	uint8_t i = 0, n = 0, u = 0, k, start;

	while (val[n])
		n++;
	while (n && val[n - 1] == ' ')
		n--;
	while (unit[u])
		u++;
	k = (uint8_t)(n + (u ? u + 1 : 0));
	if (k > PYL_COLS - 2)
		k = PYL_COLS - 2;                    /* too long: the end is cut, the label keeps a letter */
	start = (uint8_t)(PYL_COLS - k);
	while (*label && i + 1 < start)
		line[i++] = *label++;
	while (i < start)
		line[i++] = ' ';
	while (n-- && i < PYL_COLS)
		line[i++] = *val++;
	if (u && i < PYL_COLS)
		line[i++] = ' ';
	while (*unit && i < PYL_COLS)
		line[i++] = *unit++;
	while (i < PYL_COLS)
		line[i++] = ' ';
	line[i] = 0;
	LCD_DrawText(0, row, line, 0);
}

/* one value with unit, or "--" when its frame is missing */
static void CE_RowNum(uint8_t row, const char *label, int have, int32_t v, uint8_t dec, const char *unit)
{
	char val[16];

	if (have)
		*CE_Dec(val, v, dec) = 0;
	else
		*CE_Str(val, "--") = 0;
	CE_Row(row, label, val, have ? unit : "");
}

/* the set bits of an error / warning word as short names; bit3: the name of bit 3 of the second byte,
 * SYS (a fault inside a module) in the errors, COM (a module does not answer the master) in the warnings */
static void CE_RowFlags(uint8_t row, const char *label, int have, uint8_t lo, uint8_t hi, const char *bit3)
{
	char val[40];
	char *p = val;

	if (!have)
		p = CE_Str(p, "--");
	else
	{
		if (lo & 0x02) p = CE_Str(p, "OV ");      /* cell over-voltage */
		if (lo & 0x04) p = CE_Str(p, "UV ");      /* cell under-voltage */
		if (lo & 0x08) p = CE_Str(p, "OT ");      /* over-temperature */
		if (lo & 0x10) p = CE_Str(p, "UT ");      /* under-temperature */
		if (lo & 0x80) p = CE_Str(p, "DOC ");     /* discharge over-current */
		if (hi & 0x01) p = CE_Str(p, "COC ");     /* charge over-current */
		if (hi & 0x08) p = CE_Str(p, bit3);
		if (p == val)
			p = CE_Str(p, "none");
	}
	*p = 0;
	CE_Row(row, label, val, "");
}

/* Frames 0x374..0x377 name the module that holds the lowest / highest cell (voltage, temperature)
 * as text "GGMM": two hex digits for the battery group (01 = a single stack), two for the module,
 * counted from 1 (the master is 01). Read from Pylontech's firmware (US5000 V2.3),
 * docs/batteries/pylontech-can-protocol.md. Appended to a line of the cells page from column 17:
 * "module  5", or "G2 mod  5" for another group; nothing when the frame is missing or says
 * something else. */
static char *CE_Pyl_Where(char *p, int have, const uint8_t *b)
{
	uint8_t i, v[4];

	for (i = 0; have && i < 4; i++)
	{
		v[i] = b[i] >= '0' && b[i] <= '9' ? (uint8_t)(b[i] - '0') : b[i] >= 'A' && b[i] <= 'F' ? (uint8_t)(b[i] - 'A' + 10) : 0xFF;
		if (v[i] == 0xFF)
			break;
	}
	if (!have || i < 4 || b[4] > ' ')
		return p;
	p = CE_Str(p, "  ");
	if (v[0] * 16 + v[1] != 1)
		p = CE_Str(CE_Dec(CE_Str(p, "G"), v[0] * 16 + v[1], 0), " mod");
	else
		p = CE_Str(p, "module");
	return CE_DecW(p, v[2] * 16 + v[3], 0, 3);
}

/* a text right-aligned in a field of width characters */
static char *CE_StrW(char *p, const char *s, uint8_t width)
{
	uint8_t n = 0;

	while (s[n])
		n++;
	for (; n < width; width--)
		*p++ = ' ';
	return CE_Str(p, s);
}

/* pad the text in line (ending at p) with blanks up to column col */
static char *CE_Pad(char *line, char *p, uint8_t col)
{
	while (p < line + col)
		*p++ = ' ';
	return p;
}

/* draw a whole line (ending at p), padded or cut to the line width */
static void CE_Line(uint8_t row, char *line, char *p)
{
	if (p > line + PYL_COLS)
		p = line + PYL_COLS;
	p = CE_Pad(line, p, PYL_COLS);
	*p = 0;
	LCD_DrawText(0, row, line, 0);
}

enum { PYLSHOW_NONE = 0, PYLSHOW_DATA = 1, PYLSHOW_NOTPYLON = 3, PYLSHOW_NODATA = 4 };   /* s_pylShown; the last two: a message */
static uint8_t s_pylShown;                   /* what is on the screen, to clear on change */

static void CE_Pyl_DrawPage(uint8_t page)
{
	uint8_t b[8];
	uint8_t id[2];
	char head[PYL_COLS + 1];
	char line[48];
	char val[20];
	char *p;
	const char *msg = 0;
	int have;
	uint8_t kind = PYLSHOW_DATA;
	uint32_t t373 = s_pyl373Tick;            /* before OSTime: a frame arriving meanwhile cannot wrap the age */
	uint8_t fresh373 = (uint8_t)(t373 != 0 && OSTime - t373 <= PYL_STALE);   /* cell values not older than 10 s */

	if (g_bms.type != BATTYPE_PYLON)
	{
		msg = "Battery type is not PYLON";
		kind = PYLSHOW_NOTPYLON;
	}
	else if (!s_pylAny || OSTime - s_pylTick > PYL_STALE)
	{
		msg = "No data from the battery";
		kind = PYLSHOW_NODATA;
	}
	if (s_pylShown != kind)
		LCD_Clear();
	s_pylShown = kind;
	if (msg)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 2, msg, 0);
		if (kind == PYLSHOW_NOTPYLON)
		{
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "This screen needs battery", 0);
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "type PYLON (Settings,", 0);
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, "Battery Parameter).", 0);
		}
		else
		{
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "No CAN frame received.", 0);
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "Check the CAN cable. If", 0);
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, "it is fine, the battery", 0);
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 7, "may need newer firmware.", 0);
		}
		return;
	}
	p = CE_Str(head, "Stack Details       ");
	*p++ = (char)('1' + page);
	p = CE_Str(p, " of ");
	*p++ = (char)('0' + PYL_PAGES);
	*p = 0;
	LCD_DrawText(0, 0, head, 0);
	switch (page)
	{
	case 0:
		/* The battery as a whole, one value a row:
		 *   SOC                   82 %
		 *   SOH                   99 %
		 *   Voltage            49.27 V
		 *   Current             11.1 A
		 *   Power                547 W
		 *   Temperature         25.0 C
		 *   Modules          7, 474 Ah    (capacity: 0x379, else 0x35F; not every battery)
		 *   Press OK for module state     (OK: Module State, from the menu and the home screen)
		 * Row 7 tells instead while 0x372 counts a module off (CE_Pyl_Counts), the first that applies:
		 *   Modules off         1 of 7    offline (or both MOSFETs off)
		 *   Chg off 2, dischg off 1       both sides
		 *   Charging off        1 of 7    / Discharging off     1 of 7
		 * "of 7": 0x359 byte 4, the most modules ever seen (offline ones too). */
		have = CE_Pyl_Get(PF_355, b);
		CE_RowNum(1, "SOC", have, U16(b, 0), 0, "%");
		/* CE_MODIFIED: a Pace BMS (EcoWorthy, 0x359 "pN") sends a constant SOH of 100:
		 * "--" instead; any other value from it is shown */
		CE_RowNum(2, "SOH", have && !(U16(b, 2) == 100 && CE_Pyl_Id(id) && id[0] == 'p' && id[1] == 'N'),
			U16(b, 2), 0, "%");
		have = CE_Pyl_Get(PF_356, b);
		CE_RowNum(3, "Voltage", have, U16(b, 0), 2, "V");
		CE_RowNum(4, "Current", have, S16(b, 2), 1, "A");
		CE_RowNum(5, "Power", have, (int32_t)U16(b, 0) * S16(b, 2) / 1000, 0, "W");   /* 0.01 V x 0.1 A = mW */
		CE_RowNum(6, "Temperature", have, S16(b, 4), 1, "C");
		have = CE_Pyl_Get(PF_359, b);
		p = val;
		p = have ? CE_Dec(p, b[4], 0) : CE_Str(p, "--");
		if (CE_Pyl_Get(PF_379, b))
			p = CE_Str(CE_Dec(CE_Str(p, ", "), U16(b, 0), 0), " Ah");
		else if (CE_Pyl_Get(PF_35F, b))
			p = CE_Str(CE_Dec(CE_Str(p, ", "), U16(b, 4), 0), " Ah");
		*p = 0;
		{
			uint16_t on = 0, chg = 0, dis = 0, off = 0;
			const char *label = "Modules";       /* all fine, or no counts: as before */
			uint16_t k = 0;

			if (CE_Pyl_Counts(&on, &chg, &dis, &off))
			{
				if (off)
					label = "Modules off", k = off;
				else if (chg && dis)
					label = 0;
				else if (chg)
					label = "Charging off", k = chg;
				else if (dis)
					label = "Discharging off", k = dis;
			}
			if (!label)
				CE_Line(7, line, CE_Dec(CE_Str(CE_Dec(CE_Str(line, "Chg off "), chg, 0), ", dischg off "), dis, 0));
			else
			{
				if (k)
				{
					p = CE_Dec(val, k, 0);
					if (CE_Pyl_Get(PF_359, b) && b[4])
						p = CE_Dec(CE_Str(p, " of "), b[4], 0);
					*p = 0;
				}
				CE_Row(7, label, val, "");
			}
		}
		CE_Line(8, line, CE_Str(line, "Press OK for module state"));
		break;
	case PYL_PAGE_CELLS:
		/* The cells: the lowest and the highest voltage and temperature of the stack (0x373) and
		 * the module each is in (0x374..0x377, newer battery firmware):
		 *   Cell voltage
		 *    low    3.310 V  module  5
		 *    high   3.345 V  module  1
		 *   Cell temperature
		 *    low       24 C  module  1
		 *    high      26 C  module  3
		 *
		 *   Cycles (average)       882    (0x355 bytes 4..5, Pylontech V2.3; row 8: the "No cell
		 *                                  data" text below takes rows 1..7) */
		have = fresh373 && CE_Pyl_Get(PF_373, b);
		if (!have)
		{
			/* Frame 0x373 is an addition of newer battery firmware. It can also take a while
			 * after power-on until the battery sends it for the first time. */
			static const char *const k_noCells[7] = {
				"", "No cell data received.", "", "If this stays, update the",
				"firmware of the battery:", "older versions do not", "send it.",
			};
			uint8_t i;

			for (i = 0; i < 7; i++)
				CE_Line(i + 1, line, CE_Str(line, k_noCells[i]));
		}
		else
		{
			static const uint8_t k_where[4] = { PF_374, PF_375, PF_376, PF_377 };
			uint8_t w[8], i;

			CE_Line(1, line, CE_Str(line, "Cell voltage"));
			CE_Line(4, line, CE_Str(line, "Cell temperature"));
			for (i = 0; i < 4; i++)
			{
				/* rows 2, 3 the voltages (3 decimals), 5, 6 the temperatures (kelvin) */
				const char *label = i & 1 ? " high" : " low";
				int32_t v = i < 2 ? U16(b, i * 2) : (int32_t)U16(b, i * 2) - KELVIN_0C;
				uint8_t row = (uint8_t)(i < 2 ? 2 + i : 3 + i);

				p = CE_Str(CE_DecW(CE_Str(line, label), v, i < 2 ? 3 : 0, i & 1 ? 8 : 9), i < 2 ? " V" : " C");
				if (CE_Pyl_Where(p, CE_Pyl_Get(k_where[i], w), w) != p)
					CE_Line(row, line, CE_Pyl_Where(p, 1, w));
				else                         /* the battery does not say where: the value at the right
											  * edge, as on the other pages */
					CE_RowNum(row, label, 1, v, i < 2 ? 3 : 0, i < 2 ? "V" : "C");
			}
			CE_Line(7, line, line);
		}
		/* a battery that fills 0x355 up to 8 bytes with zeros (an EcoWorthy / Pace BMS) has no
		 * cycle count in it: Pylontech's cell count (bytes 6..7) is never 0 */
		have = CE_Pyl_Get(PF_355, b) && s_pylLen[PF_355] >= 8 && (b[6] | b[7]);
		CE_RowNum(8, "Cycles (average)", have, U16(b, 4), 0, "");
		break;
	case 3:
		/* How the battery is charged right now (Soft charge, chapter further down), in words for
		 * somebody who has not read the documents:
		 *   Soft charge is ON             / Soft charge is OFF
		 *   Charge mode       Reducing    off, Full current (bulk), Reducing (taper), Balancing,
		 *   Soft charge limit  10.00 A    Full, resting (rest); in place of the first three
		 *   Battery allows      35.0 A    "Discharging" while the battery reports more than 0.5 A
		 *   Highest cell       3.512 V    out, else "Not charging" while the inverter is not in
		 *   Reduce current at  3.520 V    Charge (Waiting after a start, Standby, a check): the
		 *                                 phase is what the next charge continues with, not what
		 *                                 happens now. Limit "none": the battery's own applies.
		 *   Lowest cell        3.401 V
		 *   Balancing    12 of 120 min    (the 120: SOFT_HOLD_MIN)
		 * and during a rest, where the reduce voltage plays no part:
		 *   Highest cell       3.422 V
		 *   Lowest cell        3.391 V
		 *   Ended by     one cell full
		 *   Recharge at SOC       95 % */
		{
			static const char *const k_phase[] = { "off", "Full current", "Reducing", "Balancing", "Full, resting" };
			uint8_t ph = CE_Soft_Phase();
			uint16_t lim = CE_Soft_Limit();
			uint16_t top = CE_Soft_TopMinutes();
			int out = ph != CE_SOFTPHASE_OFF && ph != CE_SOFTPHASE_REST && CE_Pyl_Get(PF_356, b) && S16(b, 2) <= -5;
			int idle = ph != CE_SOFTPHASE_OFF && ph != CE_SOFTPHASE_REST && g_invStatus.state != INVSTATE_CHARGE;

			CE_Line(1, line, CE_Str(line, ph == CE_SOFTPHASE_OFF ? "Soft charge is OFF" : "Soft charge is ON"));
			CE_Row(2, "Charge mode", out ? "Discharging" : idle ? "Not charging" : k_phase[ph], "");
			if (ph == CE_SOFTPHASE_OFF || lim == 0xFFFF)
				CE_Row(3, "Soft charge limit", ph == CE_SOFTPHASE_OFF ? "--" : "none", "");
			else
				CE_RowNum(3, "Soft charge limit", 1, lim, 2, "A");
			have = CE_Pyl_Get(PF_351, b);
			CE_RowNum(4, "Battery allows", have, S16(b, 2), 1, "A");
			have = fresh373 && CE_Pyl_Get(PF_373, b);
			CE_RowNum(5, "Highest cell", have, U16(b, 2), 3, "V");
			if (ph == CE_SOFTPHASE_REST)
			{
				CE_RowNum(6, "Lowest cell", have, U16(b, 0), 3, "V");
				CE_Row(7, "Ended by", CE_Soft_ReasonText(CE_Soft_Reason()), "");
				CE_RowNum(8, "Recharge at SOC", 1, CE_Soft_ResumeSoc(), 0, "%");
			}
			else
			{
				CE_RowNum(7, "Lowest cell", have, U16(b, 0), 3, "V");
				CE_RowNum(6, "Reduce current at", ph != CE_SOFTPHASE_OFF, CE_Soft_Target(), 3, "V");
				if (top != 0 || ph == CE_SOFTPHASE_BALANCING)
				{
					char held[16];

					*CE_Dec(CE_Str(CE_Dec(held, top, 0), " of "), SOFT_HOLD_MIN, 0) = 0;
					CE_Row(8, "Balancing", held, "min");
				}
				else
					CE_Row(8, "Balancing", "--", "");
			}
		}
		break;
	default:
		/* What the battery allows (0x351, 0x35C), charge and discharge side by side, and its flags:
		 *             Charge Discharge
		 *   Enabled       on        on
		 *   Voltage   52.8 V    45.0 V    (charge up to / discharge down to)
		 *   Max      103.6 A   337.0 A
		 *   Requests              none
		 *   Errors                none
		 *   Warnings              none
		 *   Master battery    PN, V2.3    (0x359 ID, 0x35E bytes 5..6 version; see below) */
		CE_Line(1, line, CE_Str(line, "          Charge Discharge"));
		have = CE_Pyl_Get(PF_35C, b);
		p = CE_StrW(CE_Str(line, "Enabled"), !have ? "--" : b[0] & PYL35C_CHG_EN ? "on" : "off", 9);
		CE_Line(2, line, CE_StrW(p, !have ? "--" : b[0] & PYL35C_DIS_EN ? "on" : "off", 10));
		have = CE_Pyl_Get(PF_351, b);
		*(have ? CE_Str(CE_Dec(val, U16(b, 0), 1), " V") : CE_Str(val, "--")) = 0;
		p = CE_StrW(CE_Str(line, "Voltage"), val, 9);
		*(have && U16(b, 6) ? CE_Str(CE_Dec(val, U16(b, 6), 1), " V") : CE_Str(val, "--")) = 0;
		CE_Line(3, line, CE_StrW(p, val, 10));
		*(have ? CE_Str(CE_Dec(val, S16(b, 2), 1), " A") : CE_Str(val, "--")) = 0;
		p = CE_StrW(CE_Str(line, "Max"), val, 13);
		*(have ? CE_Str(CE_Dec(val, S16(b, 4), 1), " A") : CE_Str(val, "--")) = 0;
		CE_Line(4, line, CE_StrW(p, val, 10));
		have = CE_Pyl_Get(PF_35C, b);
		p = val;
		if (!have)
			p = CE_Str(p, "--");
		else
		{
			p = CE_Str(p, b[0] & PYL35C_FORCE1 ? "frc1 " : "");
			p = CE_Str(p, b[0] & PYL35C_FORCE2 ? "frc2 " : "");
			p = CE_Str(p, b[0] & PYL35C_FULL ? "full" : "");
			if (!(b[0] & PYL35C_REQUESTS))
				p = CE_Str(p, "none");
		}
		*p = 0;
		CE_Row(5, "Requests", val, "");
		have = CE_Pyl_Get(PF_359, b);
		CE_RowFlags(6, "Errors", have, b[0], b[1], "SYS");
		CE_RowFlags(7, "Warnings", have, b[2], b[3], "COM");
		/* The master's ID (0x359 bytes 5..6: "PN" Pylontech, "pN" a Pace BMS as in an EcoWorthy, "MR")
		 * and firmware (0x35E bytes 5..6 binary, 02 03; the blanks of older firmware are no version):
		 *   Master battery   PN, V2.3   /   Master battery   pN   /   Master battery   -- */
		p = val;
		if (CE_Pyl_Id(b))
		{
			*p++ = (char)b[0];
			*p++ = (char)b[1];
		}
		have = CE_Pyl_Get(PF_35E, b) && s_pylLen[PF_35E] >= 7 && b[5] < 0x20 && b[6] < 0x20 && (b[5] | b[6]);
		if (have)
			p = CE_Dec(CE_Str(CE_Dec(CE_Str(p, p == val ? "V" : ", V"), b[5], 0), "."), b[6], 0);
		if (p == val)
			p = CE_Str(p, "--");
		*p = 0;
		CE_Row(8, "Master battery", val, "");
		break;
	}
}

static void CE_Home_DrawProt(void);
static int CE_Soft_HomeHint(char *line);
static volatile uint8_t s_protChgBlock, s_protDisBlock;   /* cell protections: charging / discharging blocked */
static volatile uint8_t s_epsCut;            /* a low cell in running EPS: SOC 0 goes to the DSPs, see CE_SocForDsp */
static volatile uint8_t s_epsCutHold;        /* the DSPs stopped EPS for it: no EPS until the grid has been back */
static volatile uint8_t s_pauseOn;                         /* Pause Battery Current: 0 A to the DSPs */

/* ---- what is blocked, and why: the one rule for the home screen and the Modbus replies ----
 * A cell protection blocks charging (highest cell too high) or discharging (lowest cell too low);
 * in EPS operation the low-cell block is not applied to the limit (0 A there ends in a fault): the
 * DSPs are made to stop EPS instead, see CE_SocForDsp, and then this rule applies again. Pause
 * Battery Current holds both directions at 0 A. */
static int CE_ChgBlockedByCell(void)
{
	return s_protChgBlock;
}

static int CE_DisBlockedByCell(void)
{
	return s_protDisBlock && !CE_InEps();
}

/* Cell Temp protections (chapter "Cell Temp protections" further down): what the blocks, the
 * registers and the clamp need here already */
#define TEMP_MIN_DEFAULT  5                  /* C: charging held below it (Victron's own batteries: 5 C) */
#define TEMP_MAX_DEFAULT  45                 /* C: charging held above it */
#define CE_TEMP_COLD      1                  /* s_tempChg bits */
#define CE_TEMP_HOT       2
static volatile uint8_t s_tempOn;            /* OFF until the user switches it on (CE_TEMP_ADDR) */
static volatile uint8_t s_tempMin = TEMP_MIN_DEFAULT, s_tempMax = TEMP_MAX_DEFAULT;   /* C */
static volatile uint8_t s_tempChg;           /* CE_TEMP_COLD / CE_TEMP_HOT: the temperature holds charging */
static volatile uint8_t s_tempCount;         /* readings at a limit in a row */
static volatile int16_t s_tempLo, s_tempHi;  /* the last plausible lowest / highest cell temperature, C */
static volatile int16_t s_tempTripC;         /* the reading that started the hold */
static volatile uint8_t s_tempTripCold;      /* ... and it was the cold limit (the CE log's texts) */
static volatile uint8_t s_tempSeen;          /* s_tempLo / s_tempHi have been set since the start */
static volatile uint32_t s_tempTick;         /* OSTime of that reading */
static volatile uint32_t s_tempHitTick;      /* OSTime of the last reading at a limit while held */

/* The hold gives way while the battery asks to be charged (0x35C force charge I / II; its own limit
 * still applies, e.g. 2 A below 0 C) and while Sofar's energy manager runs its charge after 24 h of
 * standby (g_forceChargeTimers[1], EnergyMode_0, also in Passive): that one counts down only outside
 * Standby, so a hold at 0 A would keep it, with discharging blocked and every Passive command BUSY, for
 * as long as the hold lasts. Only while that 200 W charge runs (forcedCharge; above 94 % SOC it
 * discharges 200 W instead), recognised as CE_Force_Find does: not a Time-of-use rule's charge or
 * Sofar's low-battery charge, which also set forcedCharge, at their own power; they stay held. */

/* Sofar's energy manager runs its own rules (the low-battery charge, the run after 24 h of standby):
 * not while the scheduled ForceCharge or a time-of-use rule decides (EnergyMode_0) */
static int CE_Force_OwnRules(void)
{
	return !g_forceChargeActive && !(g_storageMode == WORKMODE_TIME_OF_USE && g_touNoRule == 0);
}

/* the run after 24 h of standby or fault is on (g_forceChargeTimers[1] counts it down) */
static int CE_Force_24hRun(void)
{
	return *(volatile uint16_t *)&g_forceChargeTimers[1] != 0;
}

/* that run charges now (200 W, discharging blocked): a hold at 0 A must give way, see above */
static int CE_Force_24hCharge(void)
{
	return CE_Force_24hRun() && (SYS_FLAGS_NOW.b2.byte & SYSF_B2_FORCED_CHARGE) && CE_Force_OwnRules();
}

static int CE_Temp_GivesWay(void)
{
	uint8_t b[8];

	if (CE_Force_24hCharge())
		return 1;
	return CE_Pyl_Fresh() && CE_Pyl_Get(PF_35C, b) && (b[0] & PYL35C_FORCE_ANY);
}

/* the temperature holds charging now; also Passive mode (src/app/passive_ctrl.c): BUSY to a charge
 * command (no reason bit: 0x1278 has it) */
int CE_ChgHeldByTemp(void)
{
	return s_tempChg && !CE_Temp_GivesWay();
}

static int CE_AnyBlock(void)
{
	return s_pauseOn || CE_ChgBlockedByCell() || CE_DisBlockedByCell() || CE_ChgHeldByTemp() || CE_Soft_Resting();
}

/* the block that applies to what the inverter does now, see below */
static char CE_BlockNow(char *line);

/* Hook in Home_Draw (power flow page): one line under the battery arrow with the cell that
 * matters at the moment: the cell the block named in the state line waits for (the highest for
 * the high cell, the lowest for the low cell); with no block named, the cell of a block that is
 * active anyway (the high cell first); otherwise the highest while the battery is charged and
 * the lowest else. Only with a Pylontech battery that sends
 * frame 0x373 within CE_CELLS_SHOW_OK (1.500 .. 5.500 V); nothing is drawn without.
 * The text is 6 characters, "H3.23V" or "L3.21V", on text row 7 in columns 4..9: between
 * the battery symbol and the inverter box, whose bottom edge would cut the tops of wider text. */
static char s_cellText[10];              /* "H3.23V" / "L3.21V" on the screen, "" = none (read by
											firmware/tools/releasetest.py) */

void CE_Home_DrawCell(void)
{
	static uint8_t shown;
	uint8_t b[8], c[8];
	char *line = s_cellText;
	char *p;
	int high;
	char now;
	uint32_t t373 = s_pyl373Tick;            /* before OSTime: a frame arriving meanwhile cannot wrap the age */

	if (g_bms.type == BATTYPE_PYLON && s_pylAny && t373 != 0 && OSTime - t373 <= PYL_STALE && CE_Pyl_Get(PF_373, b)
		&& CE_CELLS_SHOW_OK(U16(b, 0), U16(b, 2)))   /* zeros at start-up and the like: nothing */
	{
		now = CE_BlockNow(0);                /* the block the state line names, if any */
		if (now == 'H' || now == 'R' || (now != 'L' && CE_ChgBlockedByCell()))
			high = 1;
		else if (now == 'L' || CE_DisBlockedByCell())
			high = 0;
		else
			high = CE_Pyl_Get(PF_356, c) && S16(c, 2) > 0;   /* charging */
		p = CE_Str(line, high ? "H" : "L");
		p = CE_Dec(p, ((high ? U16(b, 2) : U16(b, 0)) + 5) / 10, 2);   /* mV -> 0.01 V, rounded */
		*p++ = 'V';
		p = CE_Pad(line, p, 6);
		*p = 0;
		LCD_DrawText(4, 7, line, 0);
		shown = 1;
	}
	else
	{
		s_cellText[0] = 0;
		if (shown)
		{
			LCD_DrawText(4, 7, "      ", 0);
			shown = 0;
		}
	}
	CE_Home_DrawProt();
}

/* Hook in Home_Draw (power flow page): when no current flows (under 1 A by the DSPs, whose reading
 * is about 0.5 A off near zero) and the inverter is not charging, discharging or in EPS (Standby,
 * a check, a fault), or a cell protection, Pause Battery Current or the rest of Soft charge holds
 * the battery, the two blinking arrows between the battery and the inverter become plain line,
 * "------", nothing moves. The state matters: Balancing of Soft charge charges with 0.3 A and keeps its arrows.
 * The original shows the charge arrows whenever the current is not negative, also at 0 A.
 * Returns 1 when it has drawn. */
static volatile uint8_t s_battLine;             /* 1: the plain line is drawn (read by firmware/tools/releasetest.py) */

int CE_Home_BattHeld(void)
{
	static const uint8_t line[7] = { 0, 0, 0, 0xFF, 0, 0, 0 };
	int16_t a = g_invStatus.battI;
	uint16_t st = g_invStatus.state;
	int idle = st != INVSTATE_CHARGE && st != INVSTATE_DISCHARGE && st != INVSTATE_EPS;

	s_battLine = (idle || CE_AnyBlock()) && a < 100 && a > -100;
	if (!s_battLine)
		return 0;
	LCD_Icon8x7(0x0E, 0x6B, line);           /* the line through both arrow places */
	LCD_Icon8x7(0x19, 0x6B, line);
	return 1;
}

static void CE_Pyl_Draw(void)
{
	CE_Pyl_DrawPage(g_menuSel);
}

/* ---- the same pages on the home screen ----
 * The home screen of the original has three pages (power flow, values, CT powers) that Up and
 * Down cycle through. With battery type PYLON the four Pylontech pages follow as pages 4..7. */
#define HOME_PAGES_ORIG 3

static void CE_Mod_Open(uint8_t from);
static void CE_Ms_Open(uint8_t from);
enum { MODFROM_LIST = 0, MODFROM_STATE = 1 };                 /* s_modFrom, CE_Mod_Open */
enum { MSFROM_KEEP = 0, MSFROM_MENU = 1, MSFROM_HOME = 2 };   /* s_msFrom, CE_Ms_Open; KEEP: back from Per-Module Details */
static void CE_Pyl_HomeOk(void);

#ifdef CE_CAN_MONITOR
static void CE_Can_Closed(void);
#endif
static void CE_Mod_Closed(void);

#define CE_URL         "tiny.cc/me3000sp"    /* -> docs/unbricking.md */
#define CE_BOOT_URL    "tiny.cc/me3000boot"  /* -> docs/bootloader.md, the section on sharing one */
#define UPD_WARN_TICKS 30000                 /* the warning before an update: 5 minutes, time to type the address */

/* Hook in Home_Draw: 1 = the selected page is one of the Pylontech pages and has been drawn.
 * The number of pages follows the battery type each time, because the type is not always
 * known when the home screen opens after power-on (and can be changed in the settings). */
int CE_Home_DrawPage(void)
{
	uint8_t want = g_bms.type == BATTYPE_PYLON ? HOME_PAGES_ORIG + PYL_PAGES - 1 : HOME_PAGES_ORIG - 1;
	uint8_t i;

	if (!g_sysFlags.b0.inHome)
		return 0;
#ifdef CE_CAN_MONITOR
	CE_Can_Closed();                         /* the CAN Monitor closed by the menu timeout */
#endif
	CE_Mod_Closed();                         /* Per-Module Details closed by the menu timeout */
	if (g_menuTimeout == UPD_WARN_TICKS)     /* the warning before an update, closed by its timeout */
		g_menuTimeout = MENU_TICKS;
	if (g_menuLast != want)
	{
		for (i = HOME_PAGES_ORIG; i <= want; i++)
			g_menu[i] = g_menu[0];           /* keys as on the first page: Back opens the main
												menu on its first line */
		if (want >= HOME_PAGES_ORIG)
			g_menu[HOME_PAGES_ORIG].ok = CE_Pyl_HomeOk;   /* "Press OK for module state" */
		g_menuLast = want;
		if (g_menuSel > want)                /* the pages are gone: back to the first one */
		{
			g_menuSel = 0;
			LCD_Clear();
		}
	}
	if (g_menuSel < HOME_PAGES_ORIG)
		return 0;
	CE_Pyl_DrawPage(g_menuSel - HOME_PAGES_ORIG);
	return 1;
}

static void CE_Pyl_UpDown(void)
{
	if (g_key == KEY_UP)
		g_menuSel = g_menuSel ? g_menuSel - 1 : PYL_PAGES - 1;
	else if (g_key == KEY_DOWN)
		g_menuSel = g_menuSel + 1 < PYL_PAGES ? g_menuSel + 1 : 0;
	s_pylShown = PYLSHOW_NONE;               /* other page: clear first */
	CE_Pyl_Draw();
}

static void CE_Pyl_Back(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);
	g_uiPeriodicFn = 0;
	NAV_POP_SEL();
	CE_PylMenu();
}

/* OK: on page 1, while it shows the battery's values, Module State (Back there returns to page 1) */
static void CE_Pyl_Ok(void)
{
	if (g_menuSel == 0 && s_pylShown == PYLSHOW_DATA)
		CE_Ms_Open(MSFROM_MENU);
	else
		CE_Pyl_Draw();
}

/* the pages with their keys, on page sel; the caller has saved the selection of the list */
static void CE_Pyl_Install(uint8_t sel)
{
	uint8_t i;

	g_menuSel = sel;
	g_menuLast = PYL_PAGES - 1;
	for (i = 0; i < PYL_PAGES; i++)
	{
		g_menu[i].back = CE_Pyl_Back;
		g_menu[i].ok = CE_Pyl_Ok;
		g_menu[i].down = g_menu[i].up = CE_Pyl_UpDown;
	}
	s_pylShown = PYLSHOW_NONE;
	CE_Pyl_Draw();
	/* live refresh: Task08 calls g_uiPeriodicFn while this flag of the original is set (as
	 * on the home screen); Screen_Home resets both when the menu times out */
	g_uiPeriodicFn = CE_Pyl_Draw;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);
}

static void CE_Pyl_Show(void)
{
	NAV_PUSH_SEL();
	CE_Pyl_Install(0);
}

/* ---- Per-Module Details (Pylontech Batteries) ----
 * CE_MODIFIED: what every module of a Pylontech stack reports, on request. Pylontech firmware
 * (US5000 V2.3, docs/batteries/pylontech-can-protocol.md) answers two 29-bit requests on its
 * inverter port, the master for every module from its own table:
 *   0x4000000  per module 4 frames 0x4010000 + module * 0x100 + k (k 1..4; another battery group
 *              g has 0x40g0000): cells, current, voltage, temperatures, SOC, SOH, design
 *              capacity, MOSFET states, status bits, error code
 *   0x5000000  per module 5 frames 0x5010000 + ...: barcode (k 1, 2), FF (3, 4), versions (5)
 * Sent only while this screen is open (g_uiPeriodicFn is CE_Mod_Draw), with battery type PYLON:
 * 0x4000000 at once and every 10 s; 0x5000000 2 s after a 0x4000000 while a listed module has no
 * barcode yet, three times at most. Never two requests within 2 s (Pylontech: at least 2 s apart),
 * also when the screen is closed and opened again. The requests go out with the CAN poll, which
 * only runs while the battery talks CAN (not on RS485). Nothing else on the bus changes. Seen on a 7-module stack: 99.8 % of the requests
 * answered; a single US2000C does not answer. Group 1 only, up to MOD_MAX modules. */
#define MOD_MAX      16
#define MOD_ROWS     8                        /* modules on one page of the list (rows 1..8) */
#define MOD_EVERY    (10UL * OS_TICKS_PER_SEC)
#define MOD_GAP      (2UL * OS_TICKS_PER_SEC)  /* between two requests, at least */
#define MOD_NOANSWER (3UL * OS_TICKS_PER_SEC)  /* after the first request without a reply: "No answer" */
#define MOD_NOCAN    (5UL * OS_TICKS_PER_SEC)  /* open without a request sent: the CAN poll is not running */
#define MOD_STALE    (25UL * OS_TICKS_PER_SEC) /* a module's values older than this (two requests missed) are not shown */
#define MOD_SERTRIES 3
#define MODREQ_ID_DATA     0x4000000UL       /* the requests, and their answers without module and k (group 1) */
#define MODREQ_ID_SERIAL   0x5000000UL
#define MODANS_ID_MASK     0x1FFF0000UL
#define MODANS_ID_DATA     0x04010000UL
#define MODANS_ID_SERIAL   0x05010000UL
enum { MODREQ_NONE = 0, MODREQ_DATA = 4, MODREQ_SERIAL = 5 };   /* kind of a request / an answer */
/* the four data frames of a module, k - 1 (CE_Mod_Get) */
enum {
	MODF_CELLS  = 0,   /* lowest / highest cell, current, voltage */
	MODF_TEMPS  = 1,   /* cells, MOSFETs, BMS */
	MODF_SOC    = 2,   /* SOC, SOH, capacity */
	MODF_STATUS = 3    /* status bits, flags, error code */
};
/* s_modPage; Up / Down change between the first two, OK on the second opens the status page */
enum { MODPAGE_1 = 0, MODPAGE_2 = 1, MODPAGE_STATUS = 2 };
/* s_modShown */
enum {
	MODSHOW_NONE      = 0,
	MODSHOW_NOTPYLON  = 3,
	MODSHOW_WAITING   = 4,
	MODSHOW_NOANSWER  = 5,
	MODSHOW_NOCAN     = 6,
	MODSHOW_LIST      = 10,
	MODSHOW_MODULE    = 12    /* + s_modPage */
};
/* s_mbPhase: a Modbus read of the modules */
enum {
	MBPHASE_IDLE       = 0,
	MBPHASE_ASK        = 1,   /* waiting to send 0x4000000 */
	MBPHASE_COLLECT    = 2,
	MBPHASE_ASK_SER    = 3,   /* waiting to send 0x5000000 */
	MBPHASE_COLLECT_SER = 4
};

static volatile uint8_t s_modData[MOD_MAX][4][8];    /* 0x4000000: [module - 1][k - 1] */
static volatile uint8_t s_modSer[MOD_MAX][16];       /* 0x5000000 k 1, 2: the barcode */
static volatile uint8_t s_modHave[MOD_MAX];          /* bits 0..3 k 1..4, bit 4 / 5 barcode k 1 / 2 */
enum { MODHAVE_FRAMES = 0x0F, MODHAVE_BARCODE = 0x30 };   /* all four data frames, both barcode halves */
static volatile uint32_t s_modRx[MOD_MAX];           /* OSTime of the module's last 0x4000000 frame */
static volatile uint8_t s_modOpen;                   /* the screen is open: record */
static volatile uint8_t s_modRestart;                /* menu -> poll: start over (first request now) */
static uint32_t s_modReqTick;                        /* poll task: OSTime of the last 0x4000000 */
static uint8_t s_modReqState;                        /* poll task: 0 no 0x4000000 sent since the screen opened */
static uint32_t s_modLastTick;                       /* poll task: OSTime of the last request of either kind */
static uint8_t s_modLastKind;                        /* poll task: that request, MODREQ_; NONE since power-on */
static uint8_t s_modSerTries;                        /* poll task: 0x5000000 sent since the screen opened */
static volatile uint32_t s_modStart;                 /* OSTime of the first request since the screen opened */
static volatile uint8_t s_modStarted;
static volatile uint32_t s_modOpenTick;              /* OSTime when the screen opened (or OK: try again) */
static uint8_t s_modView;                            /* 0 list, 1 a module */
static uint8_t s_modSel;                             /* selected module - 1 */
static uint8_t s_modPage;                            /* page of a module, 0 / 1 */
static uint8_t s_modShown;                           /* what is on the screen, to clear on change */
static uint8_t s_modFrom;                            /* opened from: 0 the list Pylontech Batteries, 1 Module State */
static volatile uint8_t s_modEver[MOD_MAX];          /* as s_modHave, never cleared (Modbus registers) */
static volatile uint32_t s_modPollTick;              /* OSTime of the last CE_Mod_Request: the CAN poll runs */
static uint32_t s_mod4Tick;                          /* poll task: OSTime of the last 0x4000000, screen or Modbus */
static uint8_t s_mod4Sent;                           /* poll task: a 0x4000000 has gone out since power-on */

/* CE_MODIFIED (added): per-module data over Modbus (CE_REG_MOD_*, me3k_enums.h; docs/rs485-modbus.md).
 * A client writes 1 (or 2: with the serial numbers) to CE_REG_MOD_CMD. The write handler (RS485
 * task) only sets s_mbAskSer and counts s_mbWriteSeq; the poll task (CE_Mod_Request) does
 * everything else, so the two never write the same variable. A read is pending while
 * s_mbWriteSeq != s_mbDoneSeq: the state reads "busy" from the moment of the write, and the
 * "done" of an earlier read can never be taken for the new one. The poll starts a read with the
 * next 0x4000000 that goes out: Modbus makes it send one only 10 s (MOD_EVERY) after the last,
 * whoever sent that (with the screen open its own requests serve); every write until then is
 * served by that request (s_mbStartSeq is taken when it goes out). Finished when every module of
 * the battery's count (0x359) sent its 4 frames, or 3 s after the request; with 2 then one
 * 0x5000000 (2 s later, MOD_GAP), finished when the answered modules sent both serial frames, or
 * 3 s after it. */
static volatile uint32_t s_mbWriteSeq;               /* RS485 task: +1 at every accepted write (32 bits: a client
                                                      * that keeps writing to a battery without CAN never wraps it) */
static volatile uint8_t s_mbAskSer;                  /* RS485 task sets: the serial numbers too */
static volatile uint32_t s_mbWriteTick;              /* RS485 task: OSTime of the last write */
static volatile uint32_t s_mbDoneSeq;                /* poll task: s_mbWriteSeq of the last finished read */
static volatile uint8_t s_mbState;                   /* poll task: CE_MODSTATE_ of the last finished read */
static volatile uint16_t s_mbReads;                  /* poll task: finished reads */
static volatile uint32_t s_mbDoneTick;               /* poll task: OSTime of the last finished read */
static volatile uint16_t s_mbMask;                   /* poll task: modules with all 4 frames in the last read */
static volatile uint8_t s_mbPhase;                   /* poll task: MBPHASE_ */
static volatile uint8_t s_mbGot[MOD_MAX];            /* frames of the current read (bits as s_modHave) */
static uint32_t s_mbStartSeq;                        /* poll task: s_mbWriteSeq when this read began */
static uint8_t s_mbSer;                              /* poll task: this read asks for the serial numbers */
static uint8_t s_mbResult;                           /* poll task: the state of the 0x4000000 part */
static uint32_t s_mbTick;                            /* poll task: OSTime of this read's last request */

static void CE_Mod_Draw(void);

/* a listed module has no barcode yet */
static int CE_Mod_SerialMissing(void)
{
	uint8_t m, h;

	for (m = 0; m < MOD_MAX; m++)
	{
		h = s_modHave[m];
		if ((h & MODHAVE_FRAMES) && (h & MODHAVE_BARCODE) != MODHAVE_BARCODE)
			return 1;
	}
	return 0;
}

/* the number of modules the battery reports (0x359 byte 4); 0 unknown */
static uint8_t CE_Mod_Reported(void)
{
	uint8_t b[8];

	if (!CE_Pyl_Get(PF_359, b) || b[4] < 1 || b[4] > MOD_MAX)
		return 0;
	return b[4];
}

/* poll task: end the Modbus read that is running */
static void CE_Mb_Finish(uint32_t now, uint8_t result)
{
	s_mbState = result;
	s_mbReads++;
	s_mbDoneTick = now;
	s_mbPhase = MBPHASE_IDLE;
	s_mbDoneSeq = s_mbStartSeq;                  /* last: from here on the state is no longer "busy" */
}

/* poll task, every round: start, follow and end a Modbus read */
static void CE_Mb_Step(uint32_t now)
{
	uint8_t m, n, all;
	uint16_t mask;

	if (s_mbPhase == MBPHASE_IDLE)
	{
		if (s_mbWriteSeq == s_mbDoneSeq)
			return;
		s_mbSer = 0;
		s_mbPhase = MBPHASE_ASK;                 /* waiting for the request (10 s after the last) */
		return;
	}
	if (s_mbPhase == MBPHASE_COLLECT)
	{
		n = CE_Mod_Reported();
		all = n != 0;
		mask = 0;
		for (m = 0; m < MOD_MAX; m++)
		{
			if ((s_mbGot[m] & MODHAVE_FRAMES) == MODHAVE_FRAMES)
				mask |= (uint16_t)(1u << m);
			else if (m < n)
				all = 0;
		}
		if (!all && now - s_mbTick < MOD_NOANSWER)
			return;                              /* still collecting */
		s_mbMask = mask;
		s_mbResult = !mask ? CE_MODSTATE_NOANSWER : all || !n ? CE_MODSTATE_DONE : CE_MODSTATE_PARTIAL;
		if (s_mbAskSer)
		{
			s_mbSer = 1;                         /* 2 written while this read ran */
			s_mbAskSer = 0;
		}
		if (s_mbSer && mask)
			s_mbPhase = MBPHASE_ASK_SER;
		else
			CE_Mb_Finish(now, s_mbResult);
		return;
	}
	if (s_mbPhase == MBPHASE_COLLECT_SER)
	{
		all = 1;
		for (m = 0; m < MOD_MAX; m++)
			if ((s_mbMask & (1u << m)) && (s_mbGot[m] & MODHAVE_BARCODE) != MODHAVE_BARCODE)
				all = 0;
		if (all || now - s_mbTick >= MOD_NOANSWER)
			CE_Mb_Finish(now, s_mbResult);
	}
}

/* Poll (BmsCan_Poll), once a round after 0x307: the 29-bit request to send now, 0 = none.
 * Asks for the screen Per-Module Details while it is open, and for a Modbus read (CE_Mb_Step). */
uint32_t CE_Mod_Request(void)
{
	uint32_t now = OSTime;
	uint8_t kind, screen, m;

	s_modPollTick = now;
	if (g_bms.type != BATTYPE_PYLON)
		return 0;
	CE_Mb_Step(now);
	screen = g_uiPeriodicFn == CE_Mod_Draw;
	if (screen && s_modRestart)
	{
		s_modRestart = 0;
		s_modReqState = 0;
		s_modSerTries = 0;
	}
	if (!screen && s_mbPhase != MBPHASE_ASK && s_mbPhase != MBPHASE_ASK_SER)
		return 0;
	if (s_modLastKind && now - s_modLastTick < MOD_GAP)
		return 0;                                /* whatever was sent last, and for which opening */
	if ((screen && (s_modReqState == 0 || now - s_modReqTick >= MOD_EVERY))
		|| (s_mbPhase == MBPHASE_ASK && (!s_mod4Sent || now - s_mod4Tick >= MOD_EVERY)))
	{
		if (screen)
		{
			if (!s_modStarted)
			{
				s_modStart = now;
				s_modStarted = 1;
			}
			s_modReqTick = now;
			s_modReqState = 1;
		}
		if (s_mbPhase == MBPHASE_ASK)
		{
			s_mbStartSeq = s_mbWriteSeq;         /* every write up to here is served by this request */
			if (s_mbAskSer)
			{
				s_mbSer = 1;
				s_mbAskSer = 0;
			}
			for (m = 0; m < MOD_MAX; m++)
				s_mbGot[m] = 0;
			s_mbTick = now;
			s_mbPhase = MBPHASE_COLLECT;         /* after the clearing: the replies count from here */
		}
		s_mod4Tick = now;
		s_mod4Sent = 1;
		kind = MODREQ_DATA;
	}
	else if (s_mbPhase == MBPHASE_ASK_SER)
	{
		for (m = 0; m < MOD_MAX; m++)
			s_mbGot[m] &= MODHAVE_FRAMES;
		s_mbTick = now;
		s_mbPhase = MBPHASE_COLLECT_SER;
		kind = MODREQ_SERIAL;
	}
	else if (screen && s_modLastKind == MODREQ_DATA && s_modSerTries < MOD_SERTRIES && CE_Mod_SerialMissing())
	{
		s_modSerTries++;                         /* once after each 0x4000000 until the barcodes are in */
		kind = MODREQ_SERIAL;
	}
	else
		return 0;
	s_modLastTick = now;
	s_modLastKind = kind;
	return kind == MODREQ_DATA ? MODREQ_ID_DATA : MODREQ_ID_SERIAL;
}

/* CAN interrupt (BmsCan_OnRx), every frame: keep the replies while the screen is open or a Modbus
 * read runs (phase 2..4: the frames of a 0x4000000 may still come while the 0x5000000 waits) */
void CE_Mod_Record(uint32_t id, uint8_t ext, const uint8_t *d0, const uint8_t *d4, uint8_t len)
{
	uint8_t kind, m, k, i, b[8];

	if (!ext || (!s_modOpen && s_mbPhase < MBPHASE_COLLECT))
		return;
	kind = (id & MODANS_ID_MASK) == MODANS_ID_DATA ? MODREQ_DATA : (id & MODANS_ID_MASK) == MODANS_ID_SERIAL ? MODREQ_SERIAL : MODREQ_NONE;
	m = (uint8_t)(id >> 8);
	k = (uint8_t)id;
	if (!kind || m < 1 || m > MOD_MAX || k < 1 || k > (kind == MODREQ_DATA ? 4 : 5))
		return;
	for (i = 0; i < 8; i++)
		b[i] = i >= len ? 0 : i < 4 ? d0[i] : d4[i - 4];
	m--;
	if (kind == MODREQ_DATA)
	{
		for (i = 0; i < 8; i++)
			s_modData[m][k - 1][i] = b[i];
		s_modHave[m] |= (uint8_t)(1 << (k - 1));
		s_modEver[m] |= (uint8_t)(1 << (k - 1));
		s_mbGot[m] |= (uint8_t)(1 << (k - 1));
		s_modRx[m] = OSTime;
	}
	else if (k <= 2)                             /* k 5 has the master's version for every module: not used */
	{
		for (i = 0; i < 8; i++)
			s_modSer[m][(k - 1) * 8 + i] = b[i];
		s_modHave[m] |= (uint8_t)(0x10 << (k - 1));
		s_modEver[m] |= (uint8_t)(0x10 << (k - 1));
		s_mbGot[m] |= (uint8_t)(0x10 << (k - 1));
	}
}

/* the module answered one of the last requests (its values are not older than MOD_STALE) */
static int CE_Mod_Fresh(uint8_t m)
{
	uint32_t rx = s_modRx[m];                    /* before OSTime: a frame arriving now cannot make it look old */

	return (s_modHave[m] & MODHAVE_FRAMES) && OSTime - rx <= MOD_STALE;
}

/* one frame of a module, read until two copies agree (the interrupt may write meanwhile); 0 = not
 * received, or the module no longer answers: old values are not shown as if they were live */
static int CE_Mod_Get(uint8_t m, uint8_t k, uint8_t *b)
{
	uint8_t i, again;

	if (!(s_modHave[m] & (1 << k)) || !CE_Mod_Fresh(m))
		return 0;
	do
	{
		again = 0;
		for (i = 0; i < 8; i++)
			b[i] = s_modData[m][k][i];
		for (i = 0; i < 8; i++)
			if (b[i] != s_modData[m][k][i])
				again = 1;
	} while (again);
	return 1;
}

/* one frame of a module for Modbus: as CE_Mod_Get, but also old values (the age register says how
 * old); 0 = never received */
static int CE_Mod_GetAny(uint8_t m, uint8_t k, volatile uint8_t (*src)[8], uint8_t have, uint8_t *b)
{
	uint8_t i, again;

	if (!(s_modEver[m] & have))
		return 0;
	do
	{
		again = 0;
		for (i = 0; i < 8; i++)
			b[i] = src[k][i];
		for (i = 0; i < 8; i++)
			if (b[i] != src[k][i])
				again = 1;
	} while (again);
	return 1;
}

/* seconds since t, 0xFFFE at most */
static uint16_t CE_Mb_Age(uint32_t t)
{
	uint32_t d = (OSTime - t) / OS_TICKS_PER_SEC;

	return (uint16_t)(d > 0xFFFE ? 0xFFFE : d);
}

/* CE_ReadHoldingReg for CE_REG_MOD_* (me3k_enums.h): 0 and *val set, 2 outside the ranges */
static uint8_t CE_Mb_ReadReg(uint16_t *val, uint16_t reg)
{
	uint8_t b[8], m, w, n;
	uint16_t v = 0, mask;

	if (reg >= CE_REG_MOD_DATA && reg <= CE_REG_MOD_DATA_LAST)
	{
		m = (uint8_t)((reg - CE_REG_MOD_DATA) >> 4);
		w = (uint8_t)((reg - CE_REG_MOD_DATA) & 15);
		if (w == 8)
		{
			uint32_t rx = s_modRx[m];            /* before OSTime, as in CE_Mod_Fresh */

			v = (s_modEver[m] & MODHAVE_FRAMES) ? CE_Mb_Age(rx) : 0xFFFF;
		}
		else if (CE_Mod_GetAny(m, (uint8_t)(w >> 2), s_modData[m], (uint8_t)(1 << (w >> 2)), b))
		{
			if (w == 14)
				v = U16(b, 6);                   /* the error code: high word first */
			else if (w == 15)
				v = U16(b, 4);
			else
				v = U16(b, (w & 3) * 2);
		}
	}
	else if (reg >= CE_REG_MOD_SERIAL && reg <= CE_REG_MOD_SERIAL_LAST)
	{
		m = (uint8_t)((reg - CE_REG_MOD_SERIAL) >> 3);
		w = (uint8_t)((reg - CE_REG_MOD_SERIAL) & 7);
		if (CE_Mod_GetAny(m, (uint8_t)(w >> 2), (volatile uint8_t (*)[8])s_modSer[m], (uint8_t)(0x10 << (w >> 2)), b))
			v = (uint16_t)(b[(w & 3) * 2] << 8 | b[(w & 3) * 2 + 1]);
	}
	else if (reg >= CE_REG_MOD_CMD && reg <= CE_REG_MOD_CTRL_LAST)
	{
		switch (reg)
		{
		case CE_REG_MOD_STATE:
			if (s_mbWriteSeq == s_mbDoneSeq)
				v = s_mbState;
			else
			{
				uint32_t poll = s_modPollTick, wr = s_mbWriteTick;   /* before OSTime */
				uint32_t now = OSTime;

				v = g_bms.type != BATTYPE_PYLON || (now - poll > MOD_NOCAN && now - wr > MOD_NOCAN)
					? CE_MODSTATE_NOTPOSSIBLE : CE_MODSTATE_BUSY;
			}
			break;
		case CE_REG_MOD_READS:
			v = s_mbReads;
			break;
		case CE_REG_MOD_AGE_S:
			v = s_mbReads ? CE_Mb_Age(s_mbDoneTick) : 0xFFFF;
			break;
		case CE_REG_MOD_ANSWERED:
			for (mask = s_mbMask, n = 0; mask; mask >>= 1)
				n += mask & 1;
			v = n;
			break;
		case CE_REG_MOD_REPORTED:
			v = CE_Pyl_Fresh() ? CE_Mod_Reported() : 0;
			break;
		case CE_REG_MOD_MASTER_FW:
			/* 0x35E bytes 5..6 binary (02 03); the blanks of older firmware are no version (Stack Details) */
			if (CE_Pyl_Fresh() && CE_Pyl_Get(PF_35E, b) && s_pylLen[PF_35E] >= 7 && b[5] < 0x20 && b[6] < 0x20 && (b[5] | b[6]))
				v = (uint16_t)(b[5] << 8 | b[6]);
			break;
		case CE_REG_MOD_MASK:
			v = s_mbMask;
			break;
		default:
			break;                               /* CE_REG_MOD_CMD and the rest: 0 */
		}
	}
	else
		return MB_EX_BAD_REG;
	*val = v;
	return 0;
}

/* CE_WriteHoldingReg for CE_REG_MOD_CMD: 1 read the modules, 2 the same with the serial numbers.
 * RS485 task: only s_mbAskSer, s_mbWriteTick and s_mbWriteSeq (see above). Not locked by the Work
 * Mode menu (no setting). 2 = another register of the ranges (read only), 3 = another value. */
static uint8_t CE_Mb_WriteReg(uint16_t reg, uint16_t val)
{
	if (reg != CE_REG_MOD_CMD)
		return MB_EX_BAD_REG;
	if (val != 1 && val != 2)
		return MB_EX_BAD_VALUE;
	if (val == 2)
		s_mbAskSer = 1;
	s_mbWriteTick = OSTime;
	s_mbWriteSeq++;                              /* last: the read is pending from here on */
	return 0;
}

/* Pylontech's document: a field the product does not support reads FF. Shown as "--". */
#define MOD_HAS(b, i) (U16(b, i) != 0xFFFFu)

/* the number of the last module that answered (modules count from 1, the master) */
static uint8_t CE_Mod_Count(void)
{
	uint8_t m, n = 0;

	for (m = 0; m < MOD_MAX; m++)
		if (s_modHave[m] & MODHAVE_FRAMES)
			n = (uint8_t)(m + 1);
	return n;
}

/* the model by the capacity the module reports */
static char *CE_Mod_Model(char *p, uint8_t m)
{
	uint8_t b[8];
	uint16_t ah;

	if (!CE_Mod_Get(m, MODF_SOC, b) || !MOD_HAS(b, 6))
		return CE_Str(p, "--");
	ah = U16(b, 6);
	if (ah == 50)
		return CE_Str(p, "US2000");
	if (ah == 74)
		return CE_Str(p, "US3000");
	if (ah == 100)
		return CE_Str(p, "US5000");
	return CE_Str(CE_Dec(p, ah, 0), "Ah");
}

/* frame k4: bits of the status word (st) and the flags (fl) */
enum {
	MODST_ERROR      = 0x0080,   /* st: an error code is set */
	MODFL_OFFLINE    = 0x8000,   /* fl: the module is offline */
	MODFL_CHG_ON     = 0x4000,   /* fl: charge MOSFET on */
	MODFL_DIS_ON     = 0x2000    /* fl: discharge MOSFET on */
};
#define MODST_PROT_FIRST 8           /* st bits 8..14: protections, CE_Mod_State's prot[] (a bit number) */

/* the status word, the flags and the error code of a module; 0 = its frame k4 is missing
 * or says "not supported" */
static int CE_Mod_Bits(uint8_t m, uint16_t *st, uint16_t *fl, uint32_t *err)
{
	uint8_t b[8];

	if (!CE_Mod_Get(m, MODF_STATUS, b) || (!MOD_HAS(b, 0) && !MOD_HAS(b, 2)))
		return 0;                                /* missing, or FF: not supported */
	*st = U16(b, 0);
	*fl = U16(b, 2);
	*err = (uint32_t)U16(b, 4) | (uint32_t)U16(b, 6) << 16;
	return 1;
}

/* the state in a few letters (list) or words (module page) */
static const char *CE_Mod_State(uint8_t m, uint8_t longText)
{
	static const char *const prot[7] = { "Over voltage", "Under voltage", "Over temp", "Under temp",
		"Charge over curr.", "Disch. over curr.", "Locked" };
	static const char *const alarm[6] = { "Low volt. alarm", "High volt. alarm", "Low temp alarm",
		"High temp alarm", "Chg. curr. alarm", "Dis. curr. alarm" };
	uint8_t i;
	uint16_t st, fl;
	uint32_t err;

	if ((s_modHave[m] & MODHAVE_FRAMES) != MODHAVE_FRAMES || !CE_Mod_Bits(m, &st, &fl, &err))
		return longText ? "no data" : "--";
	for (i = 0; i < 7; i++)
		if (st & (1u << (MODST_PROT_FIRST + i)))
			return longText ? prot[i] : "PROT";
	if (fl & MODFL_OFFLINE)
		return longText ? "Offline" : "OFF";
	if (!(fl & MODFL_CHG_ON))
		return longText ? "Charge off" : "OFF";
	if (!(fl & MODFL_DIS_ON))
		return longText ? "Discharge off" : "OFF";
	for (i = 0; i < 6; i++)
		if (st & (1u << i))
			return longText ? alarm[i] : "ALARM";
	if (st & MODST_ERROR)
		return longText ? "Error code" : "ERR";
	return "OK";
}

static char *CE_Mod_Hex(char *p, uint8_t v)
{
	*p++ = "0123456789ABCDEF"[v >> 4];
	*p++ = "0123456789ABCDEF"[v & 15];
	return p;
}

/* the list: 8 modules a page; Up / Down move the selection, onto the next page after the 8th */
static void CE_Mod_DrawList(void)
{
	char line[48];
	char cnt[12];
	char *p;
	uint8_t n = CE_Mod_Count(), pages, page, r, m, b[8];
	int have;

	if (!n)
		return;                              /* the modules were cleared meanwhile (Task08): the next draw shows it */
	if (s_modSel >= n)
		s_modSel = n - 1;
	pages = (uint8_t)((n + MOD_ROWS - 1) / MOD_ROWS);
	page = (uint8_t)(s_modSel / MOD_ROWS);
	p = CE_Dec(CE_Str(line, "Modules: "), n, 0);  /* "Modules: 14         1 of 2" */
	cnt[0] = 0;
	if (pages > 1)
		*CE_Dec(CE_Str(CE_Dec(cnt, page + 1, 0), " of "), pages, 0) = 0;
	CE_Line(0, line, CE_StrW(p, cnt, (uint8_t)(PYL_COLS - (p - line))));
	for (r = 0; r < MOD_ROWS; r++)
	{
		m = (uint8_t)(page * MOD_ROWS + r);
		if (m >= n)
		{
			CE_Line((uint8_t)(r + 1), line, line);
			continue;
		}
		/* " 1 US5000   89%         OK": module, model, SOC, state at the right end */
		p = CE_DecW(line, m + 1, 0, 2);
		*p++ = ' ';
		p = CE_Pad(line, CE_Mod_Model(p, m), 10);
		have = CE_Mod_Get(m, MODF_SOC, b);
		p = have && MOD_HAS(b, 2) ? CE_Str(CE_DecW(p, U16(b, 2), 0, 3), "%") : CE_Str(p, " --");
		p = CE_StrW(p, CE_Mod_State(m, 0), (uint8_t)(PYL_COLS - (p - line)));
		*p = 0;
		LCD_DrawText(0, (uint8_t)(r + 1), line, m == s_modSel ? 1 : 0);
	}
}

/* something for the status page: a status bit, the offline flag or an error bit */
static int CE_Mod_HasDetails(uint8_t m)
{
	uint16_t st, fl;
	uint32_t err;

	return CE_Mod_Bits(m, &st, &fl, &err) && (st || err || (fl & MODFL_OFFLINE));
}

/* "Module 5  US2000" and the page at the end of the title line */
static void CE_Mod_Title(uint8_t m, const char *page)
{
	char line[48];

	CE_Line(0, line, CE_Str(CE_Pad(line, CE_Mod_Model(CE_Str(CE_Dec(CE_Str(line, "Module "), m + 1, 0), "  "), m), 20), page));
}

static void CE_Mod_DrawModule(void)
{
	char line[48];
	char val[24];
	char *p;
	uint8_t m = s_modSel, b[8], i;
	uint16_t st = 0, fl = 0;
	uint32_t err = 0;
	int have;

	CE_Mod_Title(m, s_modPage ? "2 of 2" : "1 of 2");
	if (s_modPage == MODPAGE_1)
	{
		have = CE_Mod_Get(m, MODF_SOC, b);
		CE_RowNum(1, "SOC", have && MOD_HAS(b, 2), U16(b, 2), 0, "%");
		CE_RowNum(2, "SOH", have && MOD_HAS(b, 4) && U16(b, 4), U16(b, 4), 0, "%");   /* 0: only the master sends its SOH */
		CE_RowNum(3, "Capacity", have && MOD_HAS(b, 6), U16(b, 6), 0, "Ah");
		have = CE_Mod_Get(m, MODF_CELLS, b);
		CE_RowNum(4, "Voltage", have && MOD_HAS(b, 6), U16(b, 6), 2, "V");
		CE_RowNum(5, "Current", have && MOD_HAS(b, 4), S16(b, 4), 1, "A");
		have = have && MOD_HAS(b, 0) && MOD_HAS(b, 2);
		p = val;
		p = have ? CE_Dec(CE_Str(CE_Dec(p, U16(b, 0), 3), ".."), U16(b, 2), 3) : CE_Str(p, "--");
		*p = 0;
		CE_Row(6, "Cells", val, have ? "V" : "");
		CE_RowNum(7, "Cell spread", have, (int32_t)U16(b, 2) - U16(b, 0), 0, "mV");
		have = CE_Mod_Get(m, MODF_TEMPS, b) && MOD_HAS(b, 0) && MOD_HAS(b, 2);
		p = val;
		p = have ? CE_Dec(CE_Str(CE_Dec(p, S16(b, 2), 1), ".."), S16(b, 0), 1) : CE_Str(p, "--");
		*p = 0;
		CE_Row(8, "Cell temp", val, have ? "C" : "");
		return;
	}
	have = CE_Mod_Get(m, MODF_TEMPS, b);
	CE_RowNum(1, "MOSFET temp", have && MOD_HAS(b, 4) && S16(b, 4) > -400, S16(b, 4), 1, "C");   /* -100.0: no sensor */
	CE_RowNum(2, "BMS temp", have && MOD_HAS(b, 6), S16(b, 6), 1, "C");
	have = CE_Mod_Bits(m, &st, &fl, &err);
	CE_Row(3, "Charge", !have ? "--" : fl & MODFL_CHG_ON ? "on" : "off", "");
	CE_Row(4, "Discharge", !have ? "--" : fl & MODFL_DIS_ON ? "on" : "off", "");
	p = val;
	if (have)
		for (i = 4; i-- > 0;)
			p = CE_Mod_Hex(p, (uint8_t)(err >> (8 * i)));
	else
		p = CE_Str(p, "--");
	*p = 0;
	CE_Row(5, "Error code", val, "");
	p = val;
	if ((s_modHave[m] & MODHAVE_BARCODE) == MODHAVE_BARCODE)
	{
		for (i = 0; i < 16 && s_modSer[m][i] >= 0x20 && s_modSer[m][i] < 0x7F; i++)
			*p++ = (char)s_modSer[m][i];
	}
	if (p == val)
		p = CE_Str(p, "--");
	*p = 0;
	CE_Row(6, "Serial", val, "");
	CE_Row(7, "State", CE_Mod_State(m, 1), "");     /* just above "Press OK for details" */
	CE_Line(8, line, CE_Mod_HasDetails(m) ? CE_Str(line, "Press OK for details") : line);
}

/* the status page: rows 1..8, the last one "... and N more" when they do not fit */
static uint8_t s_modRow, s_modItems;

static void CE_Mod_Item(const char *label, const char *val)
{
	s_modItems++;
	if (++s_modRow <= 8)
		CE_Row(s_modRow, label, val, "");
}

/* " Error bit 5" for a bit without a name */
static void CE_Mod_ItemBit(const char *what, uint8_t bit)
{
	char t[24];

	*CE_Dec(CE_Str(t, what), bit, 0) = 0;
	CE_Mod_Item(t, "");
}

static void CE_Mod_DrawStatus(void)
{
	/* status bits 0..14 (Pylontech's document; 6 is reserved); error code bits read from the
	 * firmware US5000 V2.3 (docs/batteries/pylontech-can-protocol.md) */
	static const char *const stName[15] = { " Low volt. alarm", " High volt. alarm", " Low temp alarm",
		" High temp alarm", " Charge curr. alarm", " Disch. curr. alarm", 0, " See error code",
		" Over voltage", " Under voltage", " Over temp", " Under temp", " Charge over current",
		" Disch. over current", " Locked" };
	char line[48];
	char val[12];
	uint8_t m = s_modSel, i;
	uint16_t st = 0, fl = 0;
	uint32_t err = 0;
	int have = CE_Mod_Bits(m, &st, &fl, &err);

	CE_Mod_Title(m, "Status");
	s_modRow = s_modItems = 0;
	*(have ? CE_Mod_Hex(CE_Mod_Hex(val, (uint8_t)(st >> 8)), (uint8_t)st) : CE_Str(val, "--")) = 0;
	CE_Mod_Item("Status bits", val);
	for (i = 0; i < 16; i++)
		if (st & (1u << i))
		{
			if (i < 15 && stName[i])
				CE_Mod_Item(stName[i], "");
			else
				CE_Mod_ItemBit(" Status bit ", i);
		}
	if (fl & MODFL_OFFLINE)
		CE_Mod_Item(" Offline", "");
	if (have)
		*CE_Mod_Hex(CE_Mod_Hex(CE_Mod_Hex(CE_Mod_Hex(val, (uint8_t)(err >> 24)), (uint8_t)(err >> 16)),
			(uint8_t)(err >> 8)), (uint8_t)err) = 0;
	CE_Mod_Item("Error code", val);
	for (i = 0; i < 32; i++)
		if (err & (1UL << i))
		{
			if (i == 10)
				CE_Mod_Item(" Charge MOSFET failure", "");
			else if (i == 11)
				CE_Mod_Item(" Disch. MOSFET failure", "");
			else if (i == 16)
				CE_Mod_Item(" Cell sensor fault", "");
			else
				CE_Mod_ItemBit(" Error bit ", i);
		}
	if (s_modItems > 8)
	{
		char *p = CE_Str(CE_Dec(CE_Str(line, " ... and "), s_modItems - 7, 0), " more");
		CE_Line(8, line, p);
	}
	for (i = (uint8_t)(s_modRow + 1); i <= 8; i++)
		CE_Line(i, line, line);
}

/* every second while open (g_uiPeriodicFn), and after a key */
static void CE_Mod_Draw(void)
{
	uint8_t kind, m, fresh = 0;
	uint32_t start = s_modStart, open = s_modOpenTick;   /* before OSTime, as in CE_Mod_Fresh */
	uint32_t now = OSTime;

	for (m = 0; m < MOD_MAX; m++)
		if (CE_Mod_Fresh(m))
			fresh = 1;
	if (g_bms.type != BATTYPE_PYLON)
		kind = MODSHOW_NOTPYLON;
	else if (!s_modStarted)
		kind = now - open >= MOD_NOCAN ? MODSHOW_NOCAN : MODSHOW_WAITING; /* no request has gone out: the CAN poll is not running */
	else if (fresh && now - start >= OS_TICKS_PER_SEC)
		kind = (uint8_t)(s_modView ? MODSHOW_MODULE + s_modPage : MODSHOW_LIST);  /* data */
	else if (!fresh && now - start >= MOD_NOANSWER)
		kind = MODSHOW_NOANSWER;                 /* never answered, or stopped answering */
	else
		kind = MODSHOW_WAITING;
	if (s_modShown != kind)
		LCD_Clear();
	s_modShown = kind;
	if (kind == MODSHOW_NOTPYLON)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 2, "Battery type is not PYLON", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "This screen needs battery", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "type PYLON (Settings,", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, "Battery Parameter).", 0);
	}
	else if (kind == MODSHOW_WAITING)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, "Per-Module Details", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Sending CAN request", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "0x4000000", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "Waiting for the modules...", 0);
	}
	else if (kind == MODSHOW_NOANSWER)
	{
		/* a Pace BMS ("pN" in 0x359) has no CAN receive code at all */
		static const char *const k_noAns[2][4] = {
			{ "Only some batteries send", "per-module data (newer", "Pylontech firmware). Most", "other batteries do not." },
			{ "It looks like a Pace BMS", "(EcoWorthy and others):", "these do not send", "per-module data." },
		};
		uint8_t id[2], i, pace = CE_Pyl_Id(id) && id[0] == 'p' && id[1] == 'N';

		LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, "Per-Module Details", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 2, "No answer from the battery", 0);   /* 26 columns */
		for (i = 0; i < 4; i++)
			LCD_DrawTextAligned(ALIGN_CENTER, 0, (uint8_t)(3 + i), k_noAns[pace][i], 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 7, "OK: try again", 0);
	}
	else if (kind == MODSHOW_NOCAN)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, "Per-Module Details", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 2, "No CAN communication", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "with the battery.", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "Module data comes over", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "CAN only (not RS485).", 0);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 7, "OK: try again", 0);
	}
	else if (s_modView == 0)
		CE_Mod_DrawList();
	else if (s_modPage == MODPAGE_STATUS)
		CE_Mod_DrawStatus();
	else
		CE_Mod_DrawModule();
}

/* the home screen is shown: Per-Module Details is not open (the menu timeout leaves its keys
 * without CE_Mod_Back), so its frames are no longer recorded */
static void CE_Mod_Closed(void)
{
	s_modOpen = 0;
}

/* clear what came before and ask again at once */
static void CE_Mod_Start(void)
{
	uint8_t m;

	s_modOpen = 0;
	for (m = 0; m < MOD_MAX; m++)
		s_modHave[m] = 0;
	s_modView = 0;
	s_modSel = 0;
	s_modOpenTick = OSTime;
	s_modStarted = 0;
	s_modRestart = 1;
	s_modOpen = 1;
}

static void CE_Mod_UpDown(void)
{
	uint8_t n = CE_Mod_Count();

	if (s_modView)
	{
		if (s_modPage < MODPAGE_STATUS)
			s_modPage ^= 1;                      /* the status page: Back returns */
	}
	else if (n)
	{
		if (g_key == KEY_UP)
			s_modSel = s_modSel ? s_modSel - 1 : n - 1;
		else if (g_key == KEY_DOWN)
			s_modSel = s_modSel + 1 < n ? s_modSel + 1 : 0;
		s_modShown = MODSHOW_NONE;               /* the page may change: clear */
	}
	CE_Mod_Draw();
}

static void CE_Mod_Ok(void)
{
	if (s_modShown == MODSHOW_NOANSWER || s_modShown == MODSHOW_NOCAN)
		CE_Mod_Start();
	else if (s_modShown == MODSHOW_LIST)
	{
		s_modView = 1;
		s_modPage = MODPAGE_1;
	}
	else if (s_modShown == MODSHOW_MODULE + MODPAGE_2 && CE_Mod_HasDetails(s_modSel))
		s_modPage = MODPAGE_STATUS;
	CE_Mod_Draw();
}

static void CE_Mod_Back(void)
{
	if (s_modView)
	{
		if (s_modPage == MODPAGE_STATUS)
			s_modPage = MODPAGE_2;               /* status page -> page 2 of the module */
		else
			s_modView = 0;
		CE_Mod_Draw();
		return;
	}
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);
	g_uiPeriodicFn = 0;                          /* from here on no request is sent */
	s_modOpen = 0;
	if (s_modFrom == MODFROM_STATE)
		CE_Ms_Open(MSFROM_KEEP);                 /* back to Module State, which keeps where it came from */
	else
	{
		NAV_POP_SEL();
		CE_PylMenu();
	}
}

static void CE_Mod_Open(uint8_t from)
{
	s_modFrom = from;
	if (from == MODFROM_LIST)
		NAV_PUSH_SEL();
	SYSF_B0_SET(SYSF_B0_IN_HOME, 0);    /* from the home screen: its own drawing stops */
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CE_Mod_Back;
	g_menu[0].ok = CE_Mod_Ok;
	g_menu[0].down = g_menu[0].up = CE_Mod_UpDown;
	s_modView = 0;
	s_modSel = 0;
	s_modShown = MODSHOW_NONE;
	CE_Mod_Start();
	__asm volatile ("" ::: "memory");
	g_uiPeriodicFn = CE_Mod_Draw;                /* Task08 every second; the poll sends while this is set */
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);
	CE_Mod_Draw();
}

/* from the list Pylontech Batteries */
static void CE_Mod_Show(void)
{
	CE_Mod_Open(MODFROM_LIST);
}

/* OK on Stack Details page 1 of the home screen, while it shows the battery's values */
static void CE_Pyl_HomeOk(void)
{
	if (s_pylShown == PYLSHOW_DATA)
		CE_Ms_Open(MSFROM_HOME);
}

/* ---- Module State ----
 * CE_MODIFIED (added): the module counts of frame 0x372 (CE_Pyl_Counts), a page of its
 * own because they need no module requests: OK on Stack Details page 1 (menu or home screen).
 *   Module State
 *   Modules                  7    0x359 byte 4, the most modules ever seen
 *   Online                   7
 *   Charging off             1    blocking charge - offline
 *   Discharging off          0    blocking discharge - offline
 *   Offline or both off      0    Pylontech: seen - online
 *   Charging off: a cell is       rows 6-7: what the counts most likely mean, the first that
 *   full, or too cold or hot.     applies: no counts, offline, both sides, charging, discharging
 *   OK: per-module details        Per-Module Details (0x4000000; Back returns here)
 * While the battery reports a protection (CE_BatMsg_Step), rows 6-7 name that instead:
 *   Battery: over voltage
 *   since 14:05 (16 min)
 * Counts "--" while 0x372 is missing or older than 10 s (older Pylontech firmware, a Pace BMS). */
static uint8_t s_msFrom;                     /* 1 Stack Details in the menu, 2 the home screen */

static void CE_Ms_Draw(void)
{
	static const char *const k_note[6][2] = {
		{ "", "" },
		{ "No module counts from the", "battery (frame 0x372)." },
		{ "Offline: a module is", "switched off or faulty." },
		{ "Charging, discharging off:", "too cold or hot, or fault." },
		{ "Charging off: a cell is", "full, or too cold or hot." },
		{ "Discharging off: a cell is", "low, or too cold or hot." },
	};
	char line[PYL_COLS + 1], text[28];
	uint8_t b[8], i, note;
	uint16_t on = 0, chg = 0, dis = 0, off = 0;
	uint32_t tick = s_pylTick;
	int have = g_bms.type == BATTYPE_PYLON && CE_Pyl_Counts(&on, &chg, &dis, &off);
	int haveN = g_bms.type == BATTYPE_PYLON && OSTime - tick <= PYL_STALE && CE_Pyl_Get(PF_359, b);
	int msg = CE_BatMsg_Line(text);

	note = (uint8_t)(!have ? 1 : off ? 2 : chg && dis ? 3 : chg ? 4 : dis ? 5 : 0);
	CE_Line(0, line, CE_Str(line, "Module State"));
	CE_RowNum(1, "Modules", haveN, haveN ? b[4] : 0, 0, "");
	CE_RowNum(2, "Online", have, on, 0, "");
	CE_RowNum(3, "Charging off", have, chg, 0, "");
	CE_RowNum(4, "Discharging off", have, dis, 0, "");
	CE_RowNum(5, "Offline or both off", have, off, 0, "");
	if (msg)
	{
		CE_Line(6, line, CE_Str(line, text));
		CE_BatMsg_Since(text, msg);
		CE_Line(7, line, CE_Str(line, text));
	}
	else
		for (i = 0; i < 2; i++)
			CE_Line((uint8_t)(6 + i), line, CE_Str(line, k_note[note][i]));
	CE_Line(8, line, CE_Str(line, "OK: per-module details"));
}

static void CE_Ms_Ok(void)
{
	CE_Mod_Open(MODFROM_STATE);
}

static void CE_Ms_Back(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);
	g_uiPeriodicFn = 0;
	if (s_msFrom == MSFROM_HOME)
	{
		Screen_Home();
		if (g_sysFlags.b0.inHome)
		{
			g_menuSel = HOME_PAGES_ORIG;     /* page 1 of Stack Details; CE_Home_DrawPage adds the pages again */
			LCD_Clear();
			Home_Draw();
		}
	}
	else
		CE_Pyl_Install(0);                   /* Stack Details page 1; its Back pops the menu as before */
}

/* from: 1 Stack Details, 2 the home screen; 0 = back from Per-Module Details, keep the origin */
static void CE_Ms_Open(uint8_t from)
{
	if (from)
		s_msFrom = from;
	SYSF_B0_SET(SYSF_B0_IN_HOME, 0);    /* from the home screen: its own drawing stops */
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CE_Ms_Back;
	g_menu[0].ok = CE_Ms_Ok;
	g_menu[0].down = g_menu[0].up = CE_Ms_Draw;
	LCD_Clear();
	CE_Ms_Draw();
	g_uiPeriodicFn = CE_Ms_Draw;             /* live, as the other pages (Task08, every second) */
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);
}

/* ---- Cell Volt protections (Pylontech Batteries) ----
 *
 * The original ends a charge only by the battery's current limit and a discharge by SOC and
 * stack voltage (docs/pylontech-battery-protections-details.md). With several modules a single cell
 * can be far above its limit while the stack looks normal. This optional function watches the
 * lowest / highest cell voltage the battery reports in frame 0x373:
 *
 *   highest cell >= "Max cell voltage"  ->  charging is blocked
 *   lowest cell  <= "Min cell voltage"  ->  discharging is blocked
 *
 * It acts when the frame arrives (CAN interrupt), not in the once-a-minute energy manager.
 * "Blocked" means that the current limit passed to the DSPs is 0, which is the same thing the
 * battery does itself to end a charge: a path the DSPs handle in normal operation.
 *
 * A block starts after PROT_CONFIRM readings in a row over the limit, and readings that
 * cannot be cell voltages are ignored.
 * A block is released when the cell is PROT_RELEASE_MV back inside the limit AND
 * PROT_HOLD_TICKS have passed since it last tripped. Cell voltages jump back as soon as the
 * current stops, so without the hold time the inverter would toggle between charge and
 * standby at the top.
 *
 * The function does nothing when it is switched off, when the battery type is not PYLON, or
 * when frame 0x373 has not arrived for PYL_STALE ticks (old battery firmware, RS485 only).
 *
 * Settings in the EEPROM at CE_PROT_ADDR and 0x4000 higher, 8 bytes:
 *   'C' 'E'  on (0/1)  max cell mV as 4 BCD digits (2 bytes)  min cell mV (2 bytes)  check
 * check = (sum of the five bytes before it, each taken as two BCD digits) % 100, as BCD.
 * Sofar's firmware does not use these addresses. */
#define CE_PROT_ADDR      0x3E10
#define PROT_MAX_DEFAULT  3550               /* mV */
#define PROT_MIN_DEFAULT  3155               /* a battery was seen to switch itself off at 3130 */
#define PROT_MAX_LO       3400               /* setting ranges */
#define PROT_MAX_HI       3650
#define PROT_MIN_LO       2900
#define PROT_MIN_HI       3300
#define PROT_WARN_MAX     3590               /* OK on a max above it / a min below it asks first: */
#define PROT_WARN_MIN     3110               /* 10 mV inside Pylontech's high voltage alarm 3.600 V and
                                              * the end of its low voltage alarm, 3.100 V (US5000 V2.3) */
#define PROT_STEP         5
#define PROT_RELEASE_MV   100
#define PROT_HOLD_TICKS   (30UL * 60 * OS_TICKS_PER_SEC)
#define PROT_CONFIRM      3                  /* readings in a row that start a block */
#define PROT_PLAUSIBLE_LO 2000               /* mV: outside this a reading is not a cell voltage */
#define PROT_PLAUSIBLE_HI 4500
/* a reading that can be cell voltages (lowest, highest; mV) */
#define CE_CELLS_OK(mn, mx) ((mn) >= PROT_PLAUSIBLE_LO && (mx) <= PROT_PLAUSIBLE_HI && (mn) <= (mx))


/* ON until the EEPROM says otherwise: an inverter without a stored choice (a first installation,
 * or one where the switch was never used) has the protections; a stored OFF stays OFF. They act
 * only with battery type PYLON and cell voltages on CAN. */
static volatile uint8_t s_protOn = 1;
static volatile uint8_t s_idleForReset;      /* a restart is coming: 0 A to the DSPs, no daily restart */
static volatile uint16_t s_protMax = PROT_MAX_DEFAULT, s_protMin = PROT_MIN_DEFAULT;
/* OSTime: block begun / the last 0x373 within CE_CELLS_OK */
static volatile uint32_t s_protChgTick, s_protDisTick, s_protCellTick;
static volatile uint8_t s_protCellSeen;

/* The cell voltages for what is served, logged or shown in an editor: the latest 0x373 when it passes
 * CE_CELLS_SHOW_OK (1.500 .. 5.500 V, wider than the protections' CE_CELLS_OK) and the last such frame is at
 * most PYL_STALE old; else 0, and the caller leaves the values out or writes 0 (an older frame is never used
 * instead). age (may be 0): ticks since the last such frame, 0xFFFFFFFF before the first. Plain volatile reads
 * in this order: seen, the tick, OSTime (a frame arriving meanwhile cannot wrap the age); any context. The
 * Pylontech screens show the raw frame (s_pyl373Tick) on purpose, the home cell line the raw frame within
 * CE_CELLS_SHOW_OK, CE_CellOut_Line the raw frame outside CE_CELLS_OK; the protections
 * and Soft charge keep CE_CELLS_OK and their own tick (CE_Prot_OnCells, CE_Prot_Clamp, CE_Soft_Run). */
static uint8_t CE_Cells_Get(uint8_t *b, uint32_t *age)
{
	uint8_t seen = s_cellShowSeen;
	uint32_t tick = s_cellShowTick;
	uint32_t a = seen ? OSTime - tick : 0xFFFFFFFFUL;

	if (age)
		*age = a;
	if (!seen || a > PYL_STALE || !CE_Pyl_Get(PF_373, b))
		return 0;
	return (uint8_t)CE_CELLS_SHOW_OK(U16(b, 0), U16(b, 2));
}

/* "1.4" -> 0x0104 */
static uint16_t CE_VersionWord(void)
{
	const char *v = ME3K_CE_VERSION;
	uint16_t part[2] = { 0, 0 };
	uint8_t i = 0;

	for (; *v; v++)
	{
		if (*v == '.')
		{
			if (++i > 1)
				break;
		}
		else if (*v >= '0' && *v <= '9')
			part[i] = (uint16_t)(part[i] * 10 + (*v - '0'));
	}
	return (uint16_t)((part[0] << 8) | (part[1] & 0xFF));
}

/* seconds left of the 30 minutes a block holds at least; 0 = no block, or only the voltage is waited for */
static uint16_t CE_Prot_HoldLeft(uint8_t blocked, uint32_t tripTick)
{
	uint32_t since = OSTime - tripTick;

	if (!blocked || since >= PROT_HOLD_TICKS)
		return 0;
	return (uint16_t)((PROT_HOLD_TICKS - since + OS_TICKS_PER_SEC - 1) / OS_TICKS_PER_SEC);
}

static uint16_t CE_Timing_RegValue(uint16_t reg);   /* Timing Mode over Modbus, further down */

/* The Community Edition's block of holding registers (CE_REG_FIRST..CE_REG_LAST, me3k_enums.h) for
 * Modbus_ReadHoldingReg (src/app/modbus_readholding.c): 0 and *val set, or 2 (illegal data
 * address) for a register outside the block. A register of the block without a meaning reads 0.
 * The uptime is latched when its high word is read, so a request for both words gets one value.
 * The latch is one for both ports (RS485, Task07, and the Wi-Fi module, Task10), as Sofar's
 * g_mbLastWriteReg (the high half of a 32-bit write) and the Timing Mode staging (s_tmReg*): a
 * request on one port between the two halves of a request on the other could mix them: a
 * reading made of two moments, a 32-bit value made of two clients' halves, or a write refused
 * (exception 2). Kept as one: it needs two clients that read or write the same pair at the same
 * moment; one client per inverter, or a second one that only reads, is safe. */
uint8_t CE_ReadHoldingReg(uint16_t *val, uint16_t reg)
{
	static uint32_t s_upLatch;
	static uint8_t s_upLatched;
	uint8_t latched = s_upLatched;
	uint8_t b[8];
	uint32_t age;

	s_upLatched = 0;
	if (reg >= CE_REG_MOD_CMD)
		return CE_Mb_ReadReg(val, reg);          /* per-module data, 0x1300.. */
	if (reg < CE_REG_FIRST || reg > CE_REG_LAST)
		return MB_EX_BAD_REG;
	*val = 0;
	switch (reg)
	{
	case CE_REG_UPTIME_HI:
		s_upLatch = OSTime / OS_TICKS_PER_SEC;
		s_upLatched = 1;
		*val = (uint16_t)(s_upLatch >> 16);
		break;
	case CE_REG_UPTIME_LO:
		*val = (uint16_t)(latched ? s_upLatch : OSTime / OS_TICKS_PER_SEC);
		break;
	case CE_REG_RS485_GUARD:
		*val = CE_Rs485_GuardCount();
		break;
	case CE_REG_RESTART_WHY:
		*val = CE_Rr_Why();
		break;
	case CE_REG_RESTART_BEFORE_MIN:
		*val = CE_Rr_Before();
		break;
	case CE_REG_VERSION:
		*val = CE_VersionWord();
		break;
	case CE_REG_FREE_HEAP:
		*val = (uint16_t)Heap_NeverUsed();   /* the heap area is smaller than 64 KB */
		break;
	case CE_REG_CELL_MIN_MV:
	case CE_REG_CELL_MAX_MV:
		if (CE_Cells_Get(b, 0))
			*val = reg == CE_REG_CELL_MIN_MV ? U16(b, 0) : U16(b, 2);
		break;
	case CE_REG_CELL_AGE_S:
		CE_Cells_Get(b, &age);                   /* the tick read before OSTime: no wrap to 0xFFFE */
		*val = (uint16_t)(age == 0xFFFFFFFFUL ? 0xFFFF
			: age / OS_TICKS_PER_SEC > 0xFFFE ? 0xFFFE : age / OS_TICKS_PER_SEC);
		break;
	case CE_REG_PROT_STATE:
		*val = (uint16_t)((s_protOn ? CE_PROTSTATE_ON : 0) | (CE_ChgBlockedByCell() ? CE_PROTSTATE_CHG_BLOCKED : 0)
			| (CE_DisBlockedByCell() ? CE_PROTSTATE_DIS_BLOCKED : 0) | (s_pauseOn ? CE_PROTSTATE_PAUSED : 0)
			| (CE_Soft_Phase() != CE_SOFTPHASE_OFF ? CE_PROTSTATE_SOFT_ON : 0) | (CE_Soft_Resting() ? CE_PROTSTATE_SOFT_REST : 0)
			| (s_tempOn ? CE_PROTSTATE_TEMP_ON : 0)
			| (CE_ChgHeldByTemp() ? ((s_tempChg & CE_TEMP_COLD) ? CE_PROTSTATE_TEMP_COLD : CE_PROTSTATE_TEMP_HOT) : 0));
		break;
	case CE_REG_TEMP_LIMITS:
		*val = (uint16_t)(s_tempMax << 8 | s_tempMin);
		break;
	case CE_REG_PROT_MAX_MV:
		*val = s_protMax;
		break;
	case CE_REG_PROT_MIN_MV:
		*val = s_protMin;
		break;
	case CE_REG_CHG_BLOCK_LEFT_S:
		*val = CE_Prot_HoldLeft((uint8_t)CE_ChgBlockedByCell(), s_protChgTick);
		break;
	case CE_REG_DIS_BLOCK_LEFT_S:
		*val = CE_Prot_HoldLeft((uint8_t)CE_DisBlockedByCell(), s_protDisTick);
		break;
	case CE_REG_SOFT_PHASE:
		*val = CE_Soft_Phase();
		break;
	case CE_REG_SOFT_LIMIT_CA:
		*val = CE_Soft_Phase() != CE_SOFTPHASE_OFF ? CE_Soft_Limit() : 0;
		break;
	case CE_REG_SOFT_TOP_MIN:
		*val = CE_Soft_Phase() != CE_SOFTPHASE_OFF ? CE_Soft_TopMinutes() : 0;
		break;
	case CE_REG_SOFT_REST_REASON:
		*val = CE_Soft_Reason();
		break;
	case CE_REG_SOFT_RESUME_SOC:
		*val = CE_Soft_Resting() ? CE_Soft_ResumeSoc() : 0;
		break;
	case CE_REG_TM_ON:
	case CE_REG_TM_TYPE:
	case CE_REG_TM3_START:
	case CE_REG_TM3_END:
	case CE_REG_TM3_POWER:
		*val = CE_Timing_RegValue(reg);
		break;
	default:
		break;                               /* not used yet, and CE_REG_TM_APPLY: 0 */
	}
	return 0;
}

/* Reasons for the reply to Sofar's Modbus functions 0x42 / 0x49 (src/app/modbus_sofar_fn.c) and
 * for a BUSY answer to a charge / discharge command (src/app/passive_ctrl.c): what the Community
 * Edition holds right now. The low-cell block does not apply in EPS operation, so it is not
 * reported there either (the same rule as the home screen). Pause Battery Current holds both
 * directions; it cannot be switched on in EPS operation, and EPS is off while it holds. */
uint8_t CE_BlockReasonBits(void)
{
	uint8_t r = 0;

	if (CE_ChgBlockedByCell())
		r |= SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_HIGH;
	if (CE_DisBlockedByCell())
		r |= SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_LOW;
	if (s_pauseOn)
		r |= SOFAR_BUSY_HI_BYTE_REASON_BAT_PAUSED;
	if (CE_Soft_Resting())
		r |= SOFAR_BUSY_HI_BYTE_REASON_BAT_SOFT_REST;
	return r;
}
static volatile uint8_t s_protChgCount, s_protDisCount;      /* readings over the limit in a row */
static volatile uint16_t s_protChgTripMv, s_protDisTripMv;   /* the reading that started the block */
static volatile uint16_t s_protBadFrames;                    /* readings ignored as implausible */
static volatile uint8_t s_protCellSeq;                       /* counts the frames 0x373 (Soft charge) */

static uint8_t CE_Bcd(uint8_t v)
{
	return (uint8_t)(((v / 10) << 4) | (v % 10));
}

static uint8_t CE_Bin(uint8_t bcd)
{
	return (uint8_t)((bcd >> 4) * 10 + (bcd & 15));
}

static void CE_Prot_Pack(uint8_t *r)
{
	uint8_t i, sum = 0;

	r[0] = 'C';
	r[1] = 'E';
	r[2] = s_protOn;
	r[3] = CE_Bcd(s_protMax / 100);
	r[4] = CE_Bcd(s_protMax % 100);
	r[5] = CE_Bcd(s_protMin / 100);
	r[6] = CE_Bcd(s_protMin % 100);
	for (i = 2; i < 7; i++)
		sum = (uint8_t)((sum + CE_Bin(r[i])) % 100);
	r[7] = CE_Bcd(sum);
}

static void CE_Prot_Save(void)
{
	uint8_t r[8];

	CE_Prot_Pack(r);
	CE_Rec_Save(r, CE_PROT_ADDR, 8);
}

/* Bug of the vendor's boot loader, repaired here. After a firmware update the boot loader
 * writes its "done" value 0x55 not only to its flag byte at EEPROM 0x2000 but also to 0x2010.
 * That byte is the minutes of "Charge Start" of the Timing mode table (BCD), so after every
 * update the charge window starts at minute 55: 22:50 becomes 22:55. Seen on an inverter: main
 * copy 0x2010 = 22:55, backup copy 0x6010 = 22:50, everything else unchanged.
 * The firmware always writes both copies, so a main copy whose minutes are 0x55 while the
 * backup has the same hour and other valid minutes is this overwrite: take the backup. */

static void CE_Timing_RepairAfterUpdate(void)
{
	uint8_t a[2], b[2];

	if (Eeprom_Read(a, EE_TIMING, 2) != 0 || Eeprom_Read(b, EE_TIMING + EE_MIRROR, 2) != 0)
		return;
	if (a[0] != 0x55 || b[0] == 0x55 || a[1] != b[1])
		return;                              /* not the pattern */
	if (b[1] > 0x23 || (b[1] & 0x0F) > 9 || b[0] > 0x59 || (b[0] & 0x0F) > 9)
		return;                              /* the backup is no time of day */
	Eeprom_Write(b, EE_TIMING, 2);
	g_timingCfg[0].val = (uint16_t)(b[0] | (b[1] << 8));
}

/* ---- SD Card Event Log ----
 *
 * The original has a writer for an event log on the SD card (event_csv_add.c and
 * event_csv_snap.c: /20yy/Event/Ev_yy-mm-dd.csv, one line per event and state change with the
 * readings of that moment), but a guard that is tested the wrong way round keeps it from ever
 * running. The Community Edition makes it a setting, off by default, kept in the EEPROM:
 *   'C' 'E'  on  0x34  0 0 0  0x34 + on
 * Rules of the hook (CE_EventLog_Enter, called by the writer):
 * - only with a card present and not taken (CE_Card_Taken: an update has
 *   it), and only from the supervisor and calendar tasks (priority 8, 9,
 *   or one of them raised to a mutex priority 0..4; so also the menu or RS485 task while it runs at
 *   a mutex priority, the line is locked either way). The menu and RS485 tasks could interrupt
 *   those two in the middle of a card access, FatFs is built without locking; the Wi-Fi task
 *   (priority 10, Modbus function 2: the "clock set" line, unlogged from RS485 and the menu as
 *   well) had a stack of 1 KB that FatFs plus nested interrupts could overrun (2 KB now);
 * - the scheduler is locked while the line is written, so that no other task starts a card
 *   access in the middle of this one. Interrupts stay on. */
#define CE_EVLOG_ADDR 0x3E20


static volatile uint8_t s_evLogOn;
static volatile uint16_t s_evLogLines;       /* lines written since the start */

static void CE_EvLog_Load(void)
{
	uint8_t r[8];
	uint8_t k;

	for (k = 0; k < 2; k++)
		if (Eeprom_Read(r, CE_EVLOG_ADDR + k * EE_MIRROR, 8) == 0 && r[0] == 'C' && r[1] == 'E'
			&& r[2] <= 1 && r[3] == 0x34 && r[7] == 0x34 + r[2])
		{
			s_evLogOn = r[2];
			return;
		}
}

static void CE_EvLog_Save(void)
{
	uint8_t r[8] = { 'C', 'E', 0, 0x34, 0, 0, 0, 0 };

	r[2] = s_evLogOn;
	r[7] = 0x34 + s_evLogOn;
	CE_Rec_Save(r, CE_EVLOG_ADDR, 8);
}

static int CE_EvLog_NoCard(void);          /* defined below, after g_invStatus */
#ifdef CE_CAN_MONITOR
static int CE_Can_Writing(void);           /* CAN Monitor, below */
#else
#define CE_Can_Writing() 0
#endif
#ifdef CE_SOFT_LOG
static int CE_Soft_Writing(void);          /* Soft charge log, below */
#else
#define CE_Soft_Writing() 0
#endif

static uint8_t s_ceForceLog;               /* a line that is written whatever the setting says (CE_EpsCut_Log) */

/* The update from the card (Sofar's ArmUpdate_Start, also the battery update) sets serviceHold and uses
 * the card from the menu task, which can interrupt a lower task in the middle of a card access (FatFs is
 * built without locking). While it is set away
 * from the home screen, or while the battery current is brought to 0 A before an update (the
 * flag is off then), no lower task starts one: Task09 neither checks the card (task09.c) nor
 * writes event lines, Task08 writes no energy CSV line (energy_log.c), Modbus function 0x60
 * gets no answer (modbus_sofar_fn3.c). While the home screen is shown the card is free (no path leaves
 * serviceHold set there any more: BmsUpdate_End, ArmUpdate_Start, Task06's menu time-out). */
int CE_Card_Taken(void)
{
	return (g_stateFlags.b5.serviceHold && !g_sysFlags.b0.inHome) || s_idleForReset;
}

/* 1: go on and write (the scheduler is now locked, CE_EventLog_Leave must follow) */
int CE_EventLog_Enter(void)
{
	if (CE_Card_Taken())
		return 0;
	if ((!s_evLogOn && !CE_Can_Writing() && !CE_Soft_Writing() && !s_ceForceLog) || OSIntNesting || CE_EvLog_NoCard())
		return 0;
	if (OSPrioCur >= 5 && OSPrioCur != 8 && OSPrioCur != 9)   /* see the rules above */
		return 0;
	OS_ENTER_CRITICAL();
	OSLockNesting++;
	OS_EXIT_CRITICAL();
	s_evLogLines++;
	return 1;
}

void CE_EventLog_Leave(void)
{
	OS_ENTER_CRITICAL();
	if (OSLockNesting)
		OSLockNesting--;
	OS_EXIT_CRITICAL();
	OS_Sched();
}

/* The watchdog feed from a task. Tasks run unprivileged, where the cpsid in WDT_Feed does nothing:
 * TIMER3's own feed (Timer3_Jobs) could come between the task's 0xAA and 0x55, and the chip resets at
 * once (a broken feed sequence; releasetest boot, _wdt_race). The OS critical section (BASEPRI) keeps
 * every interrupt out for those few instructions. Only needed in a task: in an interrupt the processor is
 * privileged and WDT_Feed's own cpsid works (Timer3_Jobs keeps the plain WDT_Feed). CE_WdtTimeOut: the
 * same for WDT_UpdateTimeOut, which feeds too. */
void CE_WdtFeed(void)
{
	OS_ENTER_CRITICAL();
	WDT_Feed();
	OS_EXIT_CRITICAL();
}

void CE_WdtTimeOut(uint32_t us)
{
	OS_ENTER_CRITICAL();
	WDT_UpdateTimeOut(us);
	OS_EXIT_CRITICAL();
}

static void CE_EvLogMenu(void);

static void CE_EvLog_Toggle(void)
{
	s_evLogOn = !s_evLogOn;
	CE_EvLog_Save();
	CE_EvLogMenu();
}

static void CE_EvLogMenu_Back(void)
{
	NAV_POP_SEL();
	CE_Extras();
}

static void CE_EvLogMenu(void)
{
	static const CeItem_t itemsOff[] = { { "Enable", CE_EvLog_Toggle } };
	static const CeItem_t itemsOn[] = { { "Disable", CE_EvLog_Toggle } };
	char line[PYL_COLS + 1];

	CE_List_Show(CE_EvLogMenu, s_evLogOn ? itemsOn : itemsOff, 1, CE_EvLogMenu_Back);
	CE_Line(2, line, CE_Str(line, s_evLogOn ? "Event log is ON" : "Event log is OFF"));
	CE_Line(4, line, CE_Str(line, "Events and state changes"));
	CE_Line(5, line, CE_Str(line, "go to the SD card, one"));
	CE_Line(6, line, CE_Str(line, "file per day in the"));
	CE_Line(7, line, CE_Str(line, "folder Event of the year"));
	if (CE_EvLog_NoCard())
		CE_Line(8, line, CE_Str(line, "No SD card found"));
	else if (s_evLogOn)
		CE_Line(8, line, CE_Dec(CE_Str(line, "Lines since start: "), s_evLogLines, 0));
}

static void CE_EvLogMenu_Open(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	CE_EvLogMenu();
}

/* ---- Pause Battery Current ----
 *
 * A switch that sets the charge and the discharge current limit sent to the DSPs to 0 A,
 * whatever the work mode or an external controller asks for (it acts in CE_Prot_Clamp, the
 * last step before the limits go to the DSPs, like a cell protection block). Meant for the
 * moment before a breaker is switched. It is not an isolation: the battery terminals and
 * the AC side stay live.
 * The state is kept in the EEPROM, so that a restart of the controller (the vendor's
 * firmware restarts it once a night in standby) does not switch the current back on behind
 * the user's back. The home screen says that it is paused.
 *   'C' 'E'  on  0x35  0 0 0  0x35 + on */
#define CE_PAUSE_ADDR 0x3E30
#define CE_PAUSE_TAG   0x35                  /* the record's byte 3 */

static void CE_Pause_Load(void)
{
	uint8_t r[8];
	uint8_t k;

	for (k = 0; k < 2; k++)
		if (Eeprom_Read(r, CE_PAUSE_ADDR + k * EE_MIRROR, 8) == 0 && r[0] == 'C' && r[1] == 'E'
			&& r[2] <= 1 && r[3] == CE_PAUSE_TAG && r[7] == CE_PAUSE_TAG + r[2])
		{
			s_pauseOn = r[2];
			return;
		}
}

static void CE_PauseMenu(void);

static void CE_Pause_Toggle(void)
{
	uint8_t r[8] = { 'C', 'E', 0, CE_PAUSE_TAG, 0, 0, 0, 0 };
	char line[PYL_COLS + 1];

	if (!s_pauseOn && CE_InEps())            /* it would cut the backup supply */
	{
		CE_PauseMenu();
		CE_Line(2, line, CE_Str(line, "Not possible during EPS"));
		return;
	}
	s_pauseOn = !s_pauseOn;                 /* acts with the next exchange with the DSPs (1 s) */
	r[2] = s_pauseOn;
	r[7] = CE_PAUSE_TAG + s_pauseOn;
	CE_Rec_Save(r, CE_PAUSE_ADDR, 8);
	CE_PauseMenu();
}

static void CE_PauseMenu_Back(void)
{
	NAV_POP_SEL();
	CE_Extras();
}

static void CE_PauseMenu(void)
{
	static const CeItem_t itemsOff[] = { { "Pause", CE_Pause_Toggle } };
	static const CeItem_t itemsOn[] = { { "Resume", CE_Pause_Toggle } };
	char line[PYL_COLS + 1];

	CE_List_Show(CE_PauseMenu, s_pauseOn ? itemsOn : itemsOff, 1, CE_PauseMenu_Back);
	CE_Line(2, line, CE_Str(line, s_pauseOn ? "Battery current is PAUSED" : "Battery current is normal"));
	CE_Line(3, line, CE_Str(line, "No EPS while paused."));
	CE_Line(4, line, CE_Str(line, "Charge and discharge go to"));
	CE_Line(5, line, CE_Str(line, "0 A in every work mode,"));
	CE_Line(6, line, CE_Str(line, "e.g. to switch breakers."));
	CE_Line(7, line, CE_Str(line, "Battery, AC stay live."));
	CE_Line(8, line, CE_Str(line, "Stays on after a restart."));
}

static void CE_PauseMenu_Open(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	CE_PauseMenu();
}

static void CE_TmOn_Load(void);             /* Timing Mode windows ON/OFF, further down */
static void CE_RunOnce_Load(void);          /* Run Once, further down */
static void CE_WfCut_Load(void);            /* Wi-Fi Link, further down */
static void CE_WfUpd_Load(void);            /* Updates by Wi-Fi, further down */

/* ---- CAN 0x305 Values: the battery's values in the inverter's CAN frame 0x305 ----
 *
 * Every second the inverter sends 0x305 to a CAN battery (battery types 0, 1, 2, 4, 5, 6; the
 * table of BmsCan_Poll, src/app/bmscan_poll.c), 8 zero bytes: the keep-alive of the Pylontech
 * protocol. SMA's Sunny Island fills the same frame with process values "for eventual monitoring
 * purposes" (SMA, Connecting Batteries with external BMS to SUNNY ISLAND 6.0H-11,
 * FSS-ConnectingBat-TI-en-10, section 6), and devices that listen on the bus read them there:
 *   bytes 0-1  battery voltage      U16  0.1 V
 *   bytes 2-3  battery current      S16  0.1 A, negative while charging
 *   bytes 4-5  battery temperature  S16  0.1 degC
 *   bytes 6-7  SOC                  S16  0.1 %
 * little-endian like the battery's own frames. With this setting on, the poll sends them; the
 * values are those of the Modbus registers 0x20E..0x211 (the same moment, the same sources), the
 * temperature with the battery's own tenths where it has them (CE_Can305_Temp).
 * Off by default, kept in the EEPROM:
 *   'C' 'E'  on  0x39  0 0 0  0x39 + on
 * The CAN link test of battery type 6 (BmsCan_Poll2, 0x305 with 00..07, echoed back) is not
 * touched. A battery is not expected to care: a Pylontech is sold for SMA Sunny Island, which
 * sends these values. github.com/Igor574993/me3000sp_community_edition/issues/1
 *
 * But Pylontech firmware sends its extended frames (0x373 cell voltages and the others, which
 * Stack Details, the cell limits and Soft charge need) only after it has received a 0x305 of
 * 8 zero bytes and a 0x307 "VIC"; it remembers both until it restarts (read from the US5000
 * firmware V2.3, docs/batteries/pylontech-can-protocol.md). With values in every 0x305, a battery
 * that restarts while the inverter runs would never send them again. So for battery type PYLON:
 * when the battery has been talking (0x351) for CAN305_WAIT without a 0x373, the next
 * CAN305_ZEROS frames 0x305 go out as 8 zero bytes, once. A logger on the bus sees zeros only
 * then; while cell data arrives, never. Again only after the cell data has come back or the
 * battery has been silent (CAN305_GONE), so an old battery that never sends 0x373 gets one burst. */
#define CE_CAN305_ADDR 0x3E70
#define CE_CAN305_TAG  0x39                  /* the record's byte 3 */
#define CAN305_WAIT  2000                    /* OS ticks (20 s) of battery frames without 0x373 */
#define CAN305_GONE  500                     /* OS ticks (5 s) without 0x351: the battery is gone */
#define CAN305_ZEROS 5                       /* zero frames in the burst (one a second) */

static volatile uint8_t s_can305On;
static volatile uint32_t s_can305Sent;       /* frames with values since the start (read by firmware/tools/releasetest.py) */
static uint32_t s_can305Since;               /* OSTime since the battery talks, 0 = it does not */
static uint8_t s_can305Zeros;                /* zero frames still to send */
static uint8_t s_can305Done;                 /* the burst was sent, until cells come or the battery goes */
static volatile uint32_t s_can305ZeroSent;   /* zero frames sent by this rule (read by releasetest.py) */

static void CE_Can305_Load(void)
{
	uint8_t r[8];
	uint8_t k;

	for (k = 0; k < 2; k++)
		if (Eeprom_Read(r, CE_CAN305_ADDR + k * EE_MIRROR, 8) == 0 && r[0] == 'C' && r[1] == 'E'
			&& r[2] <= 1 && r[3] == CE_CAN305_TAG && r[7] == CE_CAN305_TAG + r[2])
		{
			s_can305On = r[2];
			return;
		}
}

static void CE_Put16(uint8_t *p, int16_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)((uint16_t)v >> 8);
}

/* The temperature for 0x305 in 0.1 degC. Register 0x211 has whole degrees: a CAN battery sends
 * 0.1 degC in its 0x356 (g_pylonCan.temp), and the firmware cuts that toward zero (10.8 -> 10).
 * When the register is that value, the battery's own 0.1 degC go out (10.8, as on the Community
 * Extras battery screen); otherwise (the temperature comes from somewhere else: the DSPs, a
 * Pylontech on RS485) the register's whole degrees. Below 0 degC the handler of battery types 1
 * and 2 divides the value unsigned (BmsCan_RxPylon: -0.5 degC -> 6553): that is matched too, and
 * the battery's signed value goes out. */
static int16_t CE_Can305_Temp(void)
{
	uint16_t reg = INFO_REG(INFOREG_BATT_TEMP);
	uint16_t bat = g_pylonCan.temp;

	if ((int16_t)bat / 10 == (int16_t)reg || bat / 10 == reg)
		return (int16_t)bat;
	return (int16_t)((int16_t)reg * 10);
}

/* For BmsCan_Poll: fill the data of a 0x305 frame. 0 = the setting is off, the frame stays as
 * the table has it (8 zero bytes). */
int CE_Can305_Fill(uint8_t *d0, uint8_t *d4)
{
	uint32_t t351 = s_pyl351Tick, t373 = s_pyl373Tick;   /* before OSTime: a frame arriving meanwhile cannot wrap the age */
	uint32_t now = OSTime;

	if (!s_can305On)
		return 0;
	if (g_bms.type != BATTYPE_PYLON || t351 == 0 || now - t351 > CAN305_GONE)
	{
		s_can305Since = 0;                   /* no battery talking: start over */
		s_can305Done = 0;
		s_can305Zeros = 0;
	}
	else
	{
		if (s_can305Since == 0)
			s_can305Since = now ? now : 1;   /* the battery talks from now */
		if (t373 != 0 && now - t373 <= CAN305_WAIT)
			s_can305Done = 0;                /* cell data arrives: nothing to do */
		else if (!s_can305Done && now - s_can305Since >= CAN305_WAIT)
		{
			s_can305Done = 1;                /* talking for 20 s, no cell data for 20 s */
			s_can305Zeros = CAN305_ZEROS;
		}
	}
	if (s_can305Zeros)
	{
		s_can305Zeros--;
		s_can305ZeroSent++;
		return 0;                            /* the frame stays 8 zero bytes */
	}
	CE_Put16(d0, (int16_t)(INFO_REG(INFOREG_BATT_V) / 10));                       /* 0.01 V -> 0.1 V */
	CE_Put16(d0 + 2, (int16_t)-((int16_t)INFO_REG(INFOREG_BATT_I) / 10));        /* 0.01 A, + = charge -> 0.1 A, - = charge */
	CE_Put16(d4, CE_Can305_Temp());
	CE_Put16(d4 + 2, (int16_t)(INFO_REG(INFOREG_SOC) * 10));                   /* 1 % -> 0.1 % */
	s_can305Sent++;
	return 1;
}

static void CE_Can305Menu(void);

static void CE_Can305_Toggle(void)
{
	uint8_t r[8] = { 'C', 'E', 0, CE_CAN305_TAG, 0, 0, 0, 0 };

	s_can305On = !s_can305On;
	r[2] = s_can305On;
	r[7] = CE_CAN305_TAG + s_can305On;
	CE_Rec_Save(r, CE_CAN305_ADDR, 8);
	CE_Can305Menu();
}

static void CE_Can305Menu_Back(void)
{
	NAV_POP_SEL();
	CE_Extras();
}

static void CE_Can305Menu(void)
{
	static const CeItem_t itemsOff[] = { { "Enable", CE_Can305_Toggle } };
	static const CeItem_t itemsOn[] = { { "Disable", CE_Can305_Toggle } };
	char line[PYL_COLS + 1];

	CE_List_Show(CE_Can305Menu, s_can305On ? itemsOn : itemsOff, 1, CE_Can305Menu_Back);
	CE_Line(2, line, CE_Str(line, s_can305On ? "CAN 0x305 values: ON" : "CAN 0x305 values: OFF"));
	CE_Line(4, line, CE_Str(line, "Battery V, A, temperature"));
	CE_Line(5, line, CE_Str(line, "and SOC in CAN frame 0x305"));
	CE_Line(6, line, CE_Str(line, "(SMA Sunny Island layout),"));
	CE_Line(7, line, CE_Str(line, "for monitors on the bus."));
	CE_Line(8, line, CE_Str(line, s_can305On ? "" : "Off: 8 zero bytes"));
}

static void CE_Can305Menu_Open(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	CE_Can305Menu();
}

/* Called once by Task06 after the settings are loaded */
static void CE_Temp_Load(void);             /* Cell Temp protections, below */

void CE_Init(void)
{
	uint8_t r[8];
	uint8_t i, k, sum;
	uint16_t mx, mn;

	CE_Timing_RepairAfterUpdate();
	CE_EvLog_Load();
	CE_WfCut_Load();
	CE_WfUpd_Load();
	CE_Pause_Load();
	CE_TmOn_Load();
	CE_RunOnce_Load();
	CE_Soft_Load();
	CE_Can305_Load();
	CE_Temp_Load();
	CE_Force_Load();
	s_ceInitDone = 1;                        /* the update mark is read: CE_Rr_Step may decide */
	for (k = 0; k < 2; k++)
	{
		if (Eeprom_Read(r, CE_PROT_ADDR + k * EE_MIRROR, 8) != 0 || r[0] != 'C' || r[1] != 'E' || r[2] > 1)
			continue;
		sum = 0;
		for (i = 2; i < 7; i++)
			sum = (uint8_t)((sum + CE_Bin(r[i])) % 100);
		mx = (uint16_t)(CE_Bin(r[3]) * 100 + CE_Bin(r[4]));
		mn = (uint16_t)(CE_Bin(r[5]) * 100 + CE_Bin(r[6]));
		if (r[7] != CE_Bcd(sum) || mx < PROT_MAX_LO || mx > PROT_MAX_HI || mn < PROT_MIN_LO || mn > PROT_MIN_HI)
			continue;
		s_protMax = mx;
		s_protMin = mn;
		s_protOn = r[2];
		return;
	}
}

/* CAN interrupt, on every frame 0x373: trip or release.
 * A reading that cannot be a cell voltage is not acted on, and it does not count as cell data
 * either: a battery that sends only such frames does not renew s_protCellTick, and after
 * PYL_STALE the function stands aside and a block ends (CE_Prot_Clamp), as with no frame at all.
 * Seen on an inverter: right after a restart the protection tripped with the lowest cell at 3.24 V
 * and the limit at 3.15 V, which only a wrong first reading explains (for example a frame of zeros
 * while the battery has no values yet). s_pyl373Tick stays "any 0x373" (what the screens show). */
static void CE_Prot_OnCells(uint16_t minMv, uint16_t maxMv)
{
	uint32_t now = OSTime;
	uint8_t ok = (uint8_t)CE_CELLS_OK(minMv, maxMv);

	if (ok)
	{
		s_protCellTick = now;
		s_protCellSeen = 1;
		s_protCellSeq++;
	}
	if (!s_protOn || g_bms.type != BATTYPE_PYLON)
	{
		s_protChgBlock = s_protDisBlock = 0;
		s_protChgCount = s_protDisCount = 0;     /* a new block needs its own PROT_CONFIRM readings */
		return;
	}
	if (!ok)
	{
		if (s_protBadFrames < 9999)          /* fits "Ignored bad readings: N" in 26 columns */
			s_protBadFrames++;
		return;
	}
	/* A new block needs PROT_CONFIRM readings in a row (about one a second); a block that is
	 * already active is kept by every single reading over the limit. */
	if (maxMv >= s_protMax)
	{
		if (s_protChgBlock || ++s_protChgCount >= PROT_CONFIRM)
		{
			if (!s_protChgBlock)
			{
				g_ilinkSetIdx = 0;           /* the next exchange carries the charge limit */
				s_protChgTripMv = maxMv;
			}
			s_protChgBlock = 1;
			s_protChgTick = now;
			g_bmsChgLimitActive = 0;
		}
	}
	else
	{
		s_protChgCount = 0;
		if (s_protChgBlock && maxMv + PROT_RELEASE_MV <= s_protMax && now - s_protChgTick >= PROT_HOLD_TICKS)
			s_protChgBlock = 0;
	}
	if (minMv <= s_protMin)
	{
		if (s_protDisBlock || ++s_protDisCount >= PROT_CONFIRM)
		{
			if (!s_protDisBlock)
				s_protDisTripMv = minMv;
			s_protDisBlock = 1;
			s_protDisTick = now;
			if (!CE_InEps())                     /* not in EPS operation, see CE_InEps */
				g_bmsDischgLimitActive = 0;
		}
	}
	else
	{
		s_protDisCount = 0;
		if (s_protDisBlock && minMv >= s_protMin + PROT_RELEASE_MV && now - s_protDisTick >= PROT_HOLD_TICKS)
			s_protDisBlock = 0;
	}
}

/* ---- Cell Temp protections ----
 *
 * CE_MODIFIED (added). A last-resort stop for charging by cell temperature, for battery type PYLON
 * with frame 0x373 (bytes 4..7: lowest / highest cell temperature in K, of the whole stack). OFF until
 * the user switches it on. Pylontech allows charging from 0 to 50 C and lowers its own charge
 * limit in the cold (V2.3: full current only from 17 C, 2 A at -9..0 C). This keeps a margin, the
 * way Victron does for its own batteries (no charging below 5 C):
 *
 *   lowest cell temperature  below "Min charge temp"  ->  charging is held at 0 A ("cold")
 *   highest cell temperature above "Max charge temp"  ->  charging is held at 0 A ("hot")
 *   (the limits themselves are allowed, as the menu shows them: "Min 5 C   Max 45 C")
 *
 * Discharging is never limited by temperature (the battery stops itself at -9 and 60 C; Victron
 * does not cut loads for temperature either; it would cut EPS in a winter power cut). 0 A is the
 * path of the high-cell block (CE_Prot_Clamp): the DSPs go to Standby, no fault. The hold gives way
 * when the battery asks to be charged and to Sofar's charge after 24 h of standby (CE_Temp_GivesWay).
 * Max charge temp stays TEMP_GAP_C above Min charge temp, and each limit releases on its own.
 * A hold starts after TEMP_CONFIRM readings in a row at a limit (one a second; whole degrees, so the
 * last one can flicker), and ends when every limit that holds is TEMP_RELEASE_C back inside and
 * TEMP_HOLD_TICKS have passed since the last reading at it; at once when the function is switched
 * off or a limit is changed. A reading that cannot be a temperature (older battery firmware sends
 * 0; a broken sensor -40 C or less) is ignored; without a plausible reading for PYL_STALE ticks the
 * function stands aside. The hold lives in RAM: a restart (the daily one happens in Standby) starts
 * over. Never s_protChgBlock: Soft charge would take it for a full cell.
 *
 * Settings in the EEPROM at CE_TEMP_ADDR and 0x4000 higher, 8 bytes:
 *   'C' 'E'  on (0/1)  min C  max C  0 0  check     check = (sum of bytes 2..6) % 100, as BCD.
 * No record: OFF, 5 C, 45 C. */
#define CE_TEMP_ADDR      0x3EB0
#define TEMP_MIN_LO       0                  /* setting ranges, C; they reach room temperature so */
#define TEMP_MIN_HI       25                 /* that the function can be tried without a freezer */
#define TEMP_MAX_LO       20
#define TEMP_MAX_HI       50
#define TEMP_RELEASE_C    3
#define TEMP_GAP_C        7                  /* Max charge temp at least this above Min charge temp: each limit
                                                can release (TEMP_RELEASE_C) without reaching the other */
#define TEMP_CONFIRM      10
#define TEMP_HOLD_TICKS   (10UL * 60 * OS_TICKS_PER_SEC)
#define TEMP_PLAUSIBLE_LO 234                /* K: above -40 C */
#define TEMP_PLAUSIBLE_HI 353                /* K: 80 C */

static void CE_Temp_Save(void)
{
	uint8_t r[8];
	uint8_t i, sum = 0;

	r[0] = 'C';
	r[1] = 'E';
	r[2] = s_tempOn;
	r[3] = CE_Bcd(s_tempMin);
	r[4] = CE_Bcd(s_tempMax);
	r[5] = 0;
	r[6] = 0;
	for (i = 2; i < 7; i++)
		sum = (uint8_t)((sum + CE_Bin(r[i])) % 100);
	r[7] = CE_Bcd(sum);
	CE_Rec_Save(r, CE_TEMP_ADDR, 8);
}

static void CE_Temp_Load(void)
{
	uint8_t r[8];
	uint8_t i, k, sum, mn, mx;

	for (k = 0; k < 2; k++)
	{
		if (Eeprom_Read(r, CE_TEMP_ADDR + k * EE_MIRROR, 8) != 0 || r[0] != 'C' || r[1] != 'E' || r[2] > 1)
			continue;
		sum = 0;
		for (i = 2; i < 7; i++)
			sum = (uint8_t)((sum + CE_Bin(r[i])) % 100);
		mn = CE_Bin(r[3]);
		mx = CE_Bin(r[4]);
		if (r[7] != CE_Bcd(sum) || r[5] || r[6] || mn > TEMP_MIN_HI || mx < TEMP_MAX_LO || mx > TEMP_MAX_HI || mx < mn + TEMP_GAP_C)
			continue;
		s_tempMin = mn;
		s_tempMax = mx;
		s_tempOn = r[2];
		return;
	}
}

/* CAN interrupt, on every frame 0x373: start or end the hold (CE_Prot_Clamp applies it) */
static void CE_Temp_OnCells(uint16_t minK, uint16_t maxK)
{
	uint32_t now = OSTime;
	int16_t lo, hi;
	uint8_t at;

	if (minK < TEMP_PLAUSIBLE_LO || maxK > TEMP_PLAUSIBLE_HI || minK > maxK)
		return;                              /* not a temperature */
	lo = (int16_t)(minK - KELVIN_0C);
	hi = (int16_t)(maxK - KELVIN_0C);
	s_tempLo = lo;
	s_tempHi = hi;
	s_tempTick = now;
	s_tempSeen = 1;
	if (!s_tempOn || g_bms.type != BATTYPE_PYLON)
	{
		s_tempChg = s_tempCount = 0;
		return;
	}
	at = (uint8_t)((lo < s_tempMin ? CE_TEMP_COLD : 0) | (hi > s_tempMax ? CE_TEMP_HOT : 0));
	if (at)
	{
		if (!(at & ~s_tempChg) || ++s_tempCount >= TEMP_CONFIRM)   /* a limit that does not hold yet: confirmed */
		{
			if (!s_tempChg)
			{
				g_ilinkSetIdx = 0;           /* the next exchange carries the charge limit */
				s_tempTripC = (at & CE_TEMP_COLD) ? lo : hi;
				s_tempTripCold = (uint8_t)(at & CE_TEMP_COLD);
			}
			s_tempCount = 0;
			s_tempChg |= at;
			s_tempHitTick = now;
		}
	}
	else
		s_tempCount = 0;
	if (s_tempChg && now - s_tempHitTick >= TEMP_HOLD_TICKS)   /* each limit on its own */
	{
		if ((s_tempChg & CE_TEMP_COLD) && lo >= s_tempMin + TEMP_RELEASE_C)
			s_tempChg &= (uint8_t)~CE_TEMP_COLD;
		if ((s_tempChg & CE_TEMP_HOT) && hi <= s_tempMax - TEMP_RELEASE_C)
			s_tempChg &= (uint8_t)~CE_TEMP_HOT;
	}
}

/* ---- Soft charge: the top of a charge by the highest cell, then a rest ----
 *
 * A switch, on until the user stores another choice (s_softOn), for battery type PYLON with cell
 * data (frame 0x373) only. Described
 * for users, with what was measured and why, in docs/pylontech-charging.md.
 *
 * Sofar's firmware leaves the top of a charge to the battery's own current limit, which a US2000C
 * lowers late and in coarse steps (measured: 25 A per module, 10 A with the highest cell at
 * 3.450 V, 5 A at 3.520 V), and it charges again as soon as the battery allows it. A cell that is
 * ahead of the others then runs into a hard limit (Cell Volt protections, or the battery's own
 * protection) while the others are far from full.
 *
 * This function lowers the charge current limit that goes to the DSPs in steps while the highest
 * cell is at the target voltage, holds the cell there with the smallest current the DSPs regulate,
 * ends the charge, and keeps the battery at rest (charge limit 0 A) until its state of charge has
 * dropped a few points. It never raises a limit: what the battery allows, Max Charge (A), Pause
 * and the cell protections apply as before (CE_Prot_Clamp).
 *
 * Levels (k_softLevel): the battery's own limit, 20 A, 10 A, 5 A, and "1 A", with which the DSPs
 * deliver about 0.3 A (measured on an inverter: every limit from 0.2 to 2 A gives 0.3 A; with 0 A
 * they go to standby, and that switches a relay).
 *   down   the highest cell at the target in two readings, 15 s after the last change: to the
 *          next level that is below the limit in force and below the current that flows;
 *          the cell 20 mV over the target: straight to the lowest level
 *   up     the highest cell 45 mV or more under the target for 10 minutes and at their end not
 *          more than 2 mV over its lowest value in them: one level up, but never from 20 A to the
 *          battery's own limit. After a step down a cell first relaxes and then rises again by
 *          itself (measured: 6 to 8 minutes); that is no reason for more current. A cell that
 *          rose: the 10 minutes start again.
 *          Seen on a stack of 7 modules, one of them older, with the first version of this rule
 *          (reference = the first reading of the 10 minutes, taken while the cell still relaxed,
 *          and a step up from 20 A as well): at 92 % SOC the cell fell from 3.520 to 3.438 V in
 *          6 minutes at 18 A and then stayed; the step up put 49 A into the stack, and the cell
 *          was back at 3.527 V in 75 seconds.
 *   left   the highest cell 120 mV or more under the target for 5 minutes (a load took over): all
 *          from the start
 * The charge ends, and the rest begins, with the first of (CE_SOFTREST_, me3k_enums.h):
 *   BALANCED   a minute at the lowest level and the lowest cell at 3.450 V: nothing left to balance
 *   TIME       2 hours after the lowest level was first reached
 *   CELL       15 s at the lowest level and the highest cell still 20 mV over the target
 *   BATTERY    the battery sets its charge limit to 0 A   } only with the highest cell within 70 mV
 *   INVERTER   the DSPs report that they refuse to charge } of the target: a battery that is cold,
 *                                                            for example, must not start a rest
 *   MAXCELL    the high-cell block of Cell Volt protections tripped
 * The rest ends when the SOC is s_softDrop points under the highest SOC seen during the rest (the
 * BMS of a battery with a weak cell calls this point 55 %, and may correct itself later), when the
 * battery asks for a forced charge, or when the function is switched off. It is kept in the
 * EEPROM, because the vendor's firmware restarts the controller once a night.
 * Going to rest is the one change to standby of a charge; the levels only change a current.
 *
 * Without cell data for 30 s the function stands aside (not during a rest, which goes on).
 * CE_Task09_Step runs in the calendar task before its exchange with the DSPs, about once a second.
 *
 * EEPROM, 8 bytes each at the address and 0x4000 higher:
 *   SOFT_ADDR        'C' 'E'  on  target mV as 4 BCD digits (2 bytes)  SOC points  0x37  check
 *   SOFT_STATE_ADDR  'C' 'E'  reason of the rest (0 = none)  SOC reference (2 bytes)  0  0x38  check
 * check = (sum of bytes 2..6, each taken as two BCD digits) % 100, as BCD.
 * Sofar's firmware does not use these addresses. */
#define SOFT_ADDR           0x3E50
#define SOFT_STATE_ADDR     0x3E60
#define SOFT_TAG            0x37             /* byte 6 of the two records */
#define SOFT_STATE_TAG      0x38
#define SOFT_TARGET_DEFAULT 3520             /* mV */
#define SOFT_TARGET_LO      3450
#define SOFT_TARGET_HI      3540
#define SOFT_GAP_MV         30               /* the target stays this far under Max cell voltage */
#define SOFT_DROP_DEFAULT   5                /* SOC points */
#define SOFT_DROP_LO        2
#define SOFT_DROP_HI        20
#define SOFT_OVER_MV        20
#define SOFT_BALANCED_MV    3450
#define SOFT_NEAR_MV        70
#define SOFT_UP_MV          45
#define SOFT_FLAT_MV        2                /* a cell this far over its lowest value has not risen */
#define SOFT_LEFT_MV        120
#define SOFT_SETTLE_TICKS   (15UL * OS_TICKS_PER_SEC)
#define SOFT_BAL_TICKS      (60UL * OS_TICKS_PER_SEC)
#define SOFT_UP_TICKS       (10UL * 60 * OS_TICKS_PER_SEC)
#define SOFT_LEFT_TICKS     (5UL * 60 * OS_TICKS_PER_SEC)
#define SOFT_HOLD_TICKS     (SOFT_HOLD_MIN * 60UL * OS_TICKS_PER_SEC)
#define SOFT_STALE_TICKS    (30UL * OS_TICKS_PER_SEC)
#define SOFT_NOSOC_TICKS    (600UL * OS_TICKS_PER_SEC)   /* a rest without the SOC (no CAN frames, or no 0x355 since the start) ends */
#define SOFT_CONFIRM        3                /* rounds in a row for what the battery or the DSPs say */
#define SOFT_END_CONFIRM    10               /* rounds in a row that end a rest */
#define SOFT_LEVELS         5
#define SOFT_MIN            (SOFT_LEVELS - 1)
#define SOFT_NONE           0xFFFF

static const uint16_t k_softLevel[SOFT_LEVELS] = { SOFT_NONE, 2000, 1000, 500, 100 };   /* 0.01 A */

static volatile uint8_t s_softOn = 1;       /* ON without a stored choice, as s_protOn */
static volatile uint16_t s_softTarget = SOFT_TARGET_DEFAULT;
static volatile uint8_t s_softDrop = SOFT_DROP_DEFAULT;
static volatile uint8_t s_softLevel;         /* index into k_softLevel */
static volatile uint8_t s_softRest;          /* CE_SOFTREST_: why the battery rests, 0 = it does not */
static volatile uint8_t s_softSocRef;        /* rest: the highest SOC seen since it began */
static volatile uint8_t s_softTop;           /* the lowest level was reached in this charge */
static volatile uint8_t s_softNonZero;       /* exchanges in a row that offered the DSPs a charge current */
static uint32_t s_softStepTick, s_softTopTick, s_softBelowTick, s_softLeftTick, s_softStaleTick;
static uint16_t s_softBelowMv;
static uint8_t s_softBelow, s_softLeft, s_softStale;      /* that clock is running */
static uint8_t s_softNoSoc;                  /* a rest without SOC: since s_softNoSocTick */
static uint32_t s_softNoSocTick;
static uint8_t s_softAt, s_softOver, s_softBal;           /* readings in a row */
static uint8_t s_softBat, s_softDsp, s_softEnd;           /* rounds in a row */
static uint8_t s_softSeq;                    /* s_protCellSeq of the last reading used */

static int CE_Soft_Active(void)
{
	return s_softOn && g_bms.type == BATTYPE_PYLON;
}

/* 1: the battery rests, charging is held at 0 A */
static int CE_Soft_Resting(void)
{
	return CE_Soft_Active() && s_softRest;
}

/* the target for the highest cell, mV: the setting, and under the hard limit while that is on, but
 * never under SOFT_TARGET_LO: lower, the 70 mV of "near the top" would take in the ordinary voltage
 * of a resting cell, and a cold battery's 0 A would start a rest. With Max cell voltage under
 * 3.480 V the hard limit then ends the charge before the target is reached (a rest, "max cell"). */
static uint16_t CE_Soft_Target(void)
{
	uint16_t t = s_softTarget;

	if (s_protOn && t + SOFT_GAP_MV > s_protMax)
		t = (uint16_t)(s_protMax - SOFT_GAP_MV);
	return t < SOFT_TARGET_LO ? SOFT_TARGET_LO : t;
}

/* the charge limit of the function for the DSPs, 0.01 A; SOFT_NONE = none */
static uint16_t CE_Soft_Limit(void)
{
	if (!CE_Soft_Active())
		return SOFT_NONE;
	return s_softRest ? 0 : k_softLevel[s_softLevel];
}

/* the name of a rest reason (CE_SOFTREST_) for the display */
static const char *CE_Soft_ReasonText(uint8_t why)
{
	static const char *const k_why[CE_SOFTREST_INVERTER + 1] = { "", "all cells full", "2 hour limit", "one cell full", "battery (BMS)", "Max cell volt.", "inverter" };

	return why <= CE_SOFTREST_INVERTER ? k_why[why] : "";
}

/* CE_SOFTPHASE_ */
static uint8_t CE_Soft_Phase(void)
{
	if (!CE_Soft_Active())
		return CE_SOFTPHASE_OFF;
	if (s_softRest)
		return CE_SOFTPHASE_REST;
	return s_softLevel == 0 ? CE_SOFTPHASE_BULK : s_softLevel == SOFT_MIN ? CE_SOFTPHASE_BALANCING : CE_SOFTPHASE_TAPER;
}

/* CE_SOFTREST_: why the battery rests, 0 = it does not */
static uint8_t CE_Soft_Reason(void)
{
	return CE_Soft_Resting() ? s_softRest : 0;
}

/* minutes since the lowest level was first reached in this charge; 0 = it was not */
static uint16_t CE_Soft_TopMinutes(void)
{
	return s_softTop && !s_softRest ? (uint16_t)((OSTime - s_softTopTick) / (60UL * OS_TICKS_PER_SEC)) : 0;
}

/* rest: the SOC at which charging is allowed again */
static uint8_t CE_Soft_ResumeSoc(void)
{
	return s_softSocRef > s_softDrop ? (uint8_t)(s_softSocRef - s_softDrop) : 0;
}

/* Home screen, row 1: say that the charge current is held down, else a small charge with plenty
 * of sun looks like a fault. 1 = it is (line, if not 0, gets "Soft charge: 5 A" / "Soft charge:
 * balancing"). Only while the inverter charges. */
static int CE_Soft_HomeHint(char *line)
{
	uint8_t ph = CE_Soft_Phase();
	char *p;

	if ((ph != CE_SOFTPHASE_TAPER && ph != CE_SOFTPHASE_BALANCING)
	    || (g_invStatus.state != INVSTATE_CHARGE && g_invStatus.state != INVSTATE_CHECK_CHARGE))
		return 0;
	if (line)
	{
		p = CE_Str(line, "Soft charge: ");
		p = ph == CE_SOFTPHASE_BALANCING ? CE_Str(p, "balancing") : CE_Str(CE_Dec(p, k_softLevel[s_softLevel] / 100, 0), " A");
		*p = 0;
	}
	return 1;
}

static void CE_Soft_Put(uint16_t addr, uint8_t *r)   /* r[2..6] are set */
{
	uint8_t i, sum = 0;

	r[0] = 'C';
	r[1] = 'E';
	for (i = 2; i < 7; i++)
		sum = (uint8_t)((sum + CE_Bin(r[i])) % 100);
	r[7] = CE_Bcd(sum);
	CE_Rec_Save(r, addr, 8);
}

static int CE_Soft_Get(uint16_t addr, uint8_t *r, uint8_t tag)
{
	uint8_t i, k, sum;

	for (k = 0; k < 2; k++)
	{
		if (Eeprom_Read(r, (uint16_t)(addr + k * EE_MIRROR), 8) != 0 || r[0] != 'C' || r[1] != 'E' || r[6] != tag)
			continue;
		sum = 0;
		for (i = 2; i < 7; i++)
			sum = (uint8_t)((sum + CE_Bin(r[i])) % 100);
		if (r[7] == CE_Bcd(sum))
			return 1;
	}
	return 0;
}

static void CE_Soft_Save(void)
{
	uint8_t r[8];

	r[2] = s_softOn;
	r[3] = CE_Bcd((uint8_t)(s_softTarget / 100));
	r[4] = CE_Bcd((uint8_t)(s_softTarget % 100));
	r[5] = CE_Bcd(s_softDrop);
	r[6] = SOFT_TAG;
	CE_Soft_Put(SOFT_ADDR, r);
}

static void CE_Soft_SaveState(void)
{
	uint8_t r[8];

	r[2] = s_softRest;
	r[3] = CE_Bcd((uint8_t)(s_softSocRef / 100));
	r[4] = CE_Bcd((uint8_t)(s_softSocRef % 100));
	r[5] = 0;
	r[6] = SOFT_STATE_TAG;
	CE_Soft_Put(SOFT_STATE_ADDR, r);
}

static void CE_Soft_Load(void)
{
	uint8_t r[8];
	uint16_t t;
	uint8_t d;

	if (CE_Soft_Get(SOFT_ADDR, r, SOFT_TAG))
	{
		t = (uint16_t)(CE_Bin(r[3]) * 100 + CE_Bin(r[4]));
		d = CE_Bin(r[5]);
		if (r[2] <= 1 && t >= SOFT_TARGET_LO && t <= SOFT_TARGET_HI && d >= SOFT_DROP_LO && d <= SOFT_DROP_HI)
		{
			s_softTarget = t;
			s_softDrop = d;
			s_softOn = r[2];
		}
	}
	if (s_softOn && CE_Soft_Get(SOFT_STATE_ADDR, r, SOFT_STATE_TAG))
	{
		t = (uint16_t)(CE_Bin(r[3]) * 100 + CE_Bin(r[4]));
		if (r[2] >= CE_SOFTREST_BALANCED && r[2] <= CE_SOFTREST_INVERTER && t <= 100)
		{
			s_softRest = r[2];
			s_softSocRef = (uint8_t)t;
		}
	}
}

/* everything from the start: the battery's own limit, no clock running */
static void CE_Soft_ToBulk(void)
{
	s_softLevel = 0;
	s_softTop = 0;
	s_softBelow = s_softLeft = s_softStale = s_softNoSoc = 0;
	s_softAt = s_softOver = s_softBal = s_softBat = s_softDsp = s_softEnd = 0;
}

static void CE_Soft_SetLevel(uint8_t lvl)
{
	uint32_t now = OSTime;

	s_softLevel = lvl;
	s_softStepTick = now;
	s_softAt = 0;
	s_softBelow = 0;
	if (lvl == SOFT_MIN && !s_softTop)
	{
		s_softTop = 1;
		s_softTopTick = now;
	}
	g_ilinkSetIdx = 0;                       /* the next exchange carries the charge limit */
}

static void CE_Soft_Rest(uint8_t why, uint8_t haveSoc, uint8_t soc)
{
	CE_Soft_ToBulk();
	s_softRest = why;
	s_softSocRef = haveSoc ? soc : 0;
	g_ilinkSetIdx = 0;
	CE_Soft_SaveState();
}

/* the switch in the menu: a rest does not outlive the function */
static void CE_Soft_Switch(uint8_t on)
{
	s_softOn = on;
	CE_Soft_ToBulk();
	if (s_softRest)
	{
		s_softRest = 0;
		CE_Soft_SaveState();
	}
	CE_Soft_Save();
}

static uint8_t CE_Soft_Count(uint8_t n, int hit)
{
	return hit ? (uint8_t)(n < 250 ? n + 1 : n) : 0;
}

static void CE_Soft_Run(void)
{
	uint8_t b[8];
	uint32_t tPyl = s_pylTick, t351 = s_pyl351Tick, tCell = s_protCellTick;   /* before OSTime, see CE_Can305_Fill */
	uint32_t now = OSTime;
	uint16_t cmin = 0, cmax = 0, target, ref;
	int16_t ccl = 0, ibat = 0;
	uint8_t fresh, haveSoc, have351, have356, haveCells, forced, near, lvl, soc = 0;

	if (!CE_Soft_Active())
	{
		CE_Soft_ToBulk();                    /* a rest that is stored waits for the battery type */
		return;
	}
	fresh = s_pylAny && now - tPyl <= PYL_STALE;
	haveSoc = fresh && CE_Pyl_Get(PF_355, b);
	if (haveSoc)
		soc = U16(b, 0) > 100 ? 100 : (uint8_t)U16(b, 0);
	have351 = fresh && now - t351 <= PYL_STALE && CE_Pyl_Get(PF_351, b);
	if (have351)
		ccl = S16(b, 2);                     /* 0.1 A */
	have356 = fresh && CE_Pyl_Get(PF_356, b);
	if (have356)
		ibat = S16(b, 2);                    /* 0.1 A, + = charging */
	haveCells = s_protCellSeen && now - tCell <= PYL_STALE && CE_Pyl_Get(PF_373, b);
	if (haveCells)
	{
		cmin = U16(b, 0);
		cmax = U16(b, 2);
		if (!CE_CELLS_OK(cmin, cmax))
			haveCells = 0;                   /* no cell voltages, see CE_Prot_OnCells */
	}

	if (s_softRest)
	{
		/* Only the battery's SOC ends a rest. Without it (no CAN frames, e.g. the inverter polls the
		 * battery over RS485 instead) for SOFT_NOSOC_TICKS the rest ends: the function stands aside,
		 * as it does without cell voltages, and the battery's own limits apply. */
		forced = fresh && CE_Pyl_Get(PF_35C, b) && (b[0] & PYL35C_FORCE_ANY);
		if (!haveSoc && !forced)
		{
			s_softEnd = 0;                   /* the rounds that end a rest are in a row */
			if (!s_softNoSoc)
			{
				s_softNoSoc = 1;
				s_softNoSocTick = now;
			}
			else if (now - s_softNoSocTick >= SOFT_NOSOC_TICKS)
			{
				s_softNoSoc = 0;
				s_softRest = 0;
				CE_Soft_ToBulk();
				CE_Soft_SaveState();
			}
			return;
		}
		s_softNoSoc = 0;
		if (haveSoc && soc > s_softSocRef)
		{
			s_softSocRef = soc;              /* the BMS corrected itself upwards */
			CE_Soft_SaveState();
		}
		s_softEnd = CE_Soft_Count(s_softEnd, forced || (haveSoc && soc + s_softDrop <= s_softSocRef));
		if (s_softEnd >= SOFT_END_CONFIRM)
		{
			s_softRest = 0;
			CE_Soft_ToBulk();
			CE_Soft_SaveState();
		}
		return;
	}
	if (!haveCells)
	{
		if (!s_softStale)
		{
			s_softStale = 1;
			s_softStaleTick = now;
		}
		else if (now - s_softStaleTick >= SOFT_STALE_TICKS && (s_softLevel || s_softTop))
			CE_Soft_ToBulk();                /* no cell data: the function stands aside */
		return;
	}
	s_softStale = 0;
	if (s_softSeq == s_protCellSeq)
		return;                              /* no new reading since the last round */
	s_softSeq = s_protCellSeq;
	target = CE_Soft_Target();
	near = cmax + SOFT_NEAR_MV >= target;

	/* somebody else ends the charge */
	if (s_protOn && s_protChgBlock)
	{
		CE_Soft_Rest(CE_SOFTREST_MAXCELL, haveSoc, soc);
		return;
	}
	s_softBat = CE_Soft_Count(s_softBat, have351 && ccl <= 0 && near);
	s_softDsp = CE_Soft_Count(s_softDsp, (g_invStatusNow.alerts.byte & INVALERT_CHG_BLOCKED) && s_softNonZero >= 10 && near);
	if (s_softBat >= SOFT_CONFIRM || s_softDsp >= SOFT_CONFIRM)
	{
		CE_Soft_Rest(s_softBat >= SOFT_CONFIRM ? CE_SOFTREST_BATTERY : CE_SOFTREST_INVERTER, haveSoc, soc);
		return;
	}

	/* the top was left */
	if (cmax + SOFT_LEFT_MV > target)
		s_softLeft = 0;
	else if (!s_softLeft)
	{
		s_softLeft = 1;
		s_softLeftTick = now;
	}
	else if (now - s_softLeftTick >= SOFT_LEFT_TICKS && (s_softLevel || s_softTop))
	{
		CE_Soft_ToBulk();
		return;
	}

	if (s_softTop && now - s_softTopTick >= SOFT_HOLD_TICKS)
	{
		CE_Soft_Rest(CE_SOFTREST_TIME, haveSoc, soc);
		return;
	}
	s_softAt = CE_Soft_Count(s_softAt, cmax >= target);
	s_softOver = CE_Soft_Count(s_softOver, cmax >= target + SOFT_OVER_MV);
	s_softBal = CE_Soft_Count(s_softBal, cmin >= SOFT_BALANCED_MV);
	if (s_softLevel == SOFT_MIN)
	{
		if (s_softBal >= 2 && now - s_softStepTick >= SOFT_BAL_TICKS)
		{
			CE_Soft_Rest(CE_SOFTREST_BALANCED, haveSoc, soc);
			return;
		}
		if (s_softOver >= 2 && now - s_softStepTick >= SOFT_SETTLE_TICKS)
		{
			CE_Soft_Rest(CE_SOFTREST_CELL, haveSoc, soc);
			return;
		}
	}
	else if (s_softOver >= 2)
	{
		CE_Soft_SetLevel(SOFT_MIN);
		return;
	}
	else if (s_softAt >= 2 && now - s_softStepTick >= SOFT_SETTLE_TICKS)
	{
		/* below the limit in force and below the current that flows: a step that changes nothing
		 * would only cost its 15 seconds */
		ref = k_softLevel[s_softLevel];
		if (g_bms.maxChargeA < ref)
			ref = g_bms.maxChargeA;
		if (have351 && (uint32_t)ccl * 10 < ref)
			ref = (uint16_t)(ccl * 10);
		if (have356 && ibat > 0 && (uint32_t)ibat * 10 < ref)
			ref = (uint16_t)(ibat * 10);
		lvl = (uint8_t)(s_softLevel + 1);
		while (lvl < SOFT_MIN && k_softLevel[lvl] >= ref)
			lvl++;
		CE_Soft_SetLevel(lvl);
		return;
	}

	/* more current again, up to the first level: the battery's own limit comes back only when
	 * the top was left (above) */
	if (s_softLevel <= 1 || cmax + SOFT_UP_MV > target)
		s_softBelow = 0;
	else if (!s_softBelow)
	{
		s_softBelow = 1;
		s_softBelowTick = now;
		s_softBelowMv = cmax;
	}
	else
	{
		if (cmax < s_softBelowMv)
			s_softBelowMv = cmax;            /* the lowest value of these 10 minutes */
		if (now - s_softBelowTick >= SOFT_UP_TICKS)
		{
			if (cmax <= s_softBelowMv + SOFT_FLAT_MV)
				CE_Soft_SetLevel((uint8_t)(s_softLevel - 1));
			else
			{
				s_softBelowTick = now;       /* it rises by itself: look again in 10 minutes */
				s_softBelowMv = cmax;
			}
		}
	}
}

#ifdef CE_SOFT_LOG
/* ---- Soft charge log (developer build option CE_SOFT_LOG, see docs/pylontech-charging.md) ----
 *
 * Not in a normal build: `t.cmd gccbuild --opt Og --link --define CE_SOFT_LOG` adds it, and
 * prepare_release never does. For a charge that is to be looked at afterwards (a night on an
 * inverter): with battery type PYLON and a card in the inverter, a line goes to the event log
 * of the day (/20yy/Event/Ev_yy-mm-dd.csv) every 5 seconds, and at once when the phase, the
 * level or the reason of the rest change, also while Soft charge is off and whatever the
 * setting "SD Card Event Log" says. About 3 MB a day. tools/softlog.py reads the files.
 *
 * hh:mm:ss,SC2,phase,level,limit,reason,ccl,ibms,vbms,cmin,cmax,flags,idsp,state,alerts,socref,
 *          soc,active,cvl,tbms,tcmin,tcmax,prot,chgw,upsec,upmv,leftsec,topmin,maxid,<the event
 *          log's own columns: Vg,Fg,Io,Vbus,Vmid,Ibb,Vbat,Ibat,Tinv,Tbat,SOC,DCI,Ibcl,Ibdl>
 *   phase    CE_SOFTPHASE_: 0 off, 1 bulk, 2 taper, 3 balancing, 4 rest
 *   level    index into k_softLevel, 0..4       limit    of Soft charge, 0.01 A, -1 = none
 *   reason   of the rest, CE_SOFTREST_          ccl      the battery's charge limit, 0.1 A
 *   ibms     battery current by the BMS, 0.1 A  vbms     battery voltage by the BMS, 0.01 V
 *   cmin, cmax  cell voltages, mV               flags    byte 0 of frame 0x35C, hex
 *   idsp     battery current by the DSPs, 0.01 A         state    inverter state
 *   alerts   the DSPs' alert word (register 0x22B), hex; bit 6 = charging refused
 *   socref   the SOC reference of the rest      soc      SOC by the BMS
 *   active   g_bmsChgLimitActive at this moment, 0.01 A: between two exchanges it holds the
 *            battery's value or a step of the vendor's ramp; what the DSPs were given is the
 *            column Ibcl at the end of the line
 *   cvl      the battery's charge voltage, 0.1 V         tbms     battery temperature, 0.1 C
 *   tcmin, tcmax  cell temperatures, C          prot     bytes 0..3 of frame 0x359, hex
 *                                                        (protections 1, 2, alarms 1, 2)
 *   chgw     the charge power asked of the DSPs, W (g_dspChargePowerW)
 *   upsec, upmv   the rule "up": seconds its 10 minutes have run (-1 = not running) and the
 *                 lowest cell value in them, mV
 *   leftsec  the rule "the top was left": seconds its 5 minutes have run, -1 = not running
 *   topmin   minutes since the lowest level was first reached, 0 = it was not
 *   maxid    the name of the highest cell (frame 0x375), empty when the battery sends none
 * Fields of a frame the battery has not sent are 0. */

static uint8_t s_softLogWriting;

static int CE_Soft_Writing(void)
{
	return s_softLogWriting;
}

static char *CE_Soft_Hex(char *p, uint8_t v)
{
	*p++ = "0123456789ABCDEF"[v >> 4];
	*p++ = "0123456789ABCDEF"[v & 15];
	return p;
}

static void CE_Soft_Log(void)
{
	static uint8_t rounds, last = 0xFF;
	static char line[176];                   /* static: not on the stack of the calendar task */
	uint8_t b[8];
	char *p;
	uint8_t sig = (uint8_t)(CE_Soft_Phase() * 40 + s_softLevel * 8 + s_softRest);
	uint16_t lim = CE_Soft_Limit(), alerts = g_invStatusNow.alerts.w;
	uint32_t now = OSTime, tick;
	int16_t ccl = 0, ibms = 0, tbms = 0, tcmin = 0, tcmax = 0;
	uint16_t vbms = 0, cmin = 0, cmax = 0, soc = 0, cvl = 0;
	uint8_t flags = 0, i;

	/* Not in the first minute after the start: whether a card is there is not known at once, and a
	 * write without a card holds the scheduler for seconds (seen in the emulator: the keys of the
	 * set-up wizard of a first start were lost). */
	if (g_bms.type != BATTYPE_PYLON || now < 60UL * OS_TICKS_PER_SEC || CE_EvLog_NoCard())
		return;
	if (sig == last && ++rounds < 5)
		return;
	rounds = 0;
	last = sig;
	if (CE_Pyl_Get(PF_351, b))
	{
		cvl = U16(b, 0);
		ccl = S16(b, 2);
	}
	if (CE_Pyl_Get(PF_356, b))
	{
		vbms = U16(b, 0);
		ibms = S16(b, 2);
		tbms = S16(b, 4);
	}
	tick = s_pyl373Tick;                     /* before OSTime: a frame arriving meanwhile cannot wrap the age */
	if (tick && OSTime - tick <= PYL_STALE && CE_Pyl_Get(PF_373, b))   /* the temperatures as sent, while fresh */
	{
		tcmin = (int16_t)(U16(b, 4) - KELVIN_0C);
		tcmax = (int16_t)(U16(b, 6) - KELVIN_0C);
	}
	if (CE_Cells_Get(b, 0))                  /* the voltages only when plausible and fresh, else 0 */
	{
		cmin = U16(b, 0);
		cmax = U16(b, 2);
	}
	if (CE_Pyl_Get(PF_355, b))
		soc = U16(b, 0);
	if (CE_Pyl_Get(PF_35C, b))
		flags = b[0];
	p = CE_Str(line, "SC2,");
	p = CE_Str(CE_Dec(p, CE_Soft_Phase(), 0), ",");
	p = CE_Str(CE_Dec(p, s_softLevel, 0), ",");
	p = CE_Str(CE_Dec(p, lim == SOFT_NONE ? -1 : (int32_t)lim, 0), ",");
	p = CE_Str(CE_Dec(p, s_softRest, 0), ",");
	p = CE_Str(CE_Dec(p, ccl, 0), ",");
	p = CE_Str(CE_Dec(p, ibms, 0), ",");
	p = CE_Str(CE_Dec(p, vbms, 0), ",");
	p = CE_Str(CE_Dec(p, cmin, 0), ",");
	p = CE_Str(CE_Dec(p, cmax, 0), ",");
	p = CE_Soft_Hex(p, flags);
	p = CE_Str(CE_Dec(CE_Str(p, ","), (int16_t)INFO_REG(INFOREG_BATT_I), 0), ",");
	p = CE_Str(CE_Dec(p, g_invStatus.state, 0), ",");
	p = CE_Soft_Hex(CE_Soft_Hex(p, (uint8_t)(alerts >> 8)), (uint8_t)alerts);
	p = CE_Str(CE_Dec(CE_Str(p, ","), s_softSocRef, 0), ",");
	p = CE_Str(CE_Dec(p, soc, 0), ",");
	p = CE_Str(CE_Dec(p, g_bmsChgLimitActive, 0), ",");
	p = CE_Str(CE_Dec(p, cvl, 0), ",");
	p = CE_Str(CE_Dec(p, tbms, 0), ",");
	p = CE_Str(CE_Dec(p, tcmin, 0), ",");
	p = CE_Str(CE_Dec(p, tcmax, 0), ",");
	b[0] = b[1] = b[2] = b[3] = 0;
	(void)CE_Pyl_Get(PF_359, b);
	for (i = 0; i < 4; i++)
		p = CE_Soft_Hex(p, b[i]);
	p = CE_Str(CE_Dec(CE_Str(p, ","), g_dspChargePowerW, 0), ",");
	p = CE_Str(CE_Dec(p, s_softBelow ? (int32_t)((now - s_softBelowTick) / OS_TICKS_PER_SEC) : -1, 0), ",");
	p = CE_Str(CE_Dec(p, s_softBelow ? s_softBelowMv : 0, 0), ",");
	p = CE_Str(CE_Dec(p, s_softLeft ? (int32_t)((now - s_softLeftTick) / OS_TICKS_PER_SEC) : -1, 0), ",");
	p = CE_Str(CE_Dec(p, CE_Soft_TopMinutes(), 0), ",");
	if (CE_Pyl_Get(PF_375, b))
		for (i = 0; i < 8 && b[i] > ' ' && b[i] < 0x7F; i++)
			*p++ = b[i] == ',' ? ';' : (char)b[i];
	s_softLogWriting = 1;
	EventCsv_Add((const uint8_t *)line, (uint8_t)(p - line));
	s_softLogWriting = 0;
}
#endif /* CE_SOFT_LOG */


/* ---- The "today" energy counters do not go back ----
 * The eight counters of block 0 (g_energyStats[0]: Modbus 0x218..0x21B, the Energy Statistic page, the
 * sums at midnight) are the DSPs' own, copied at every exchange. The DSP saves them to its EEPROM
 * only now and then (about every 15 minutes) and reads them back from there at every hello of the
 * controller: after each restart of the controller (daily restart, Reboot Device, software update)
 * they came back lower. Here the lost part is kept as an offset per counter and added until the DSPs
 * start a new day, which they do when the day byte of the frames changes.
 * The first exchange after a start compares with block 0 as loaded from the EEPROM (saved before
 * every planned restart and every 10 minutes), if its date is today. */
static uint32_t s_enOff[8];                  /* added to what the DSPs report */
static uint32_t s_enRaw[8];                  /* what they reported last */
static uint8_t s_enDay;                      /* the day byte sent with it */
static uint8_t s_enHave;                     /* 0 until the first exchange after the start */
#ifdef CE_SOFT_LOG
static uint32_t s_enLogSaved[8], s_enLogFirst[8];   /* block 0 as loaded and the DSPs' first values after the start */
static uint8_t s_enLogSame;                  /* the loaded block was of today and intact */
#endif

/* ILink_Exchange: takes the DSPs' eight counters (32 bytes) into block 0 */
void CE_Energy_Take(const void *dsp)
{
	uint32_t raw[8];
	uint32_t today = (uint32_t)g_clockBcd.year << 24 | (uint32_t)g_clockBcd.month << 16 | g_clockBcd.day;
	uint8_t day = g_ilinkTx[4];              /* as sent: the DSPs clear their counters when it changes */
	uint8_t i, same;

	MemCopy16(raw, dsp, 32);
	if (!s_enHave)
	{
		same = (g_energyStats[0].date & 0xFFFF00FFu) == today && day == BcdToBin(g_clockBcd.day)
			&& SumWords(&g_energyStats[0], 9) == g_energyStats[0].sum;
#ifdef CE_SOFT_LOG
		for (i = 0; i < 8; i++)
		{
			s_enLogSaved[i] = g_energyStats[0].v[i];
			s_enLogFirst[i] = raw[i];
		}
		s_enLogSame = same;
#endif
		for (i = 0; i < 8; i++)
			s_enOff[i] = (same && g_energyStats[0].v[i] > raw[i]) ? g_energyStats[0].v[i] - raw[i] : 0;
		s_enHave = 1;
	}
	else if (day != s_enDay)
	{
		for (i = 0; i < 8; i++)
			s_enOff[i] = 0;
	}
	else
	{
		for (i = 0; i < 8; i++)
			if (raw[i] < s_enRaw[i])            /* a hello in between: the DSPs went back */
				s_enOff[i] += s_enRaw[i] - raw[i];
	}
	s_enDay = day;
	for (i = 0; i < 8; i++)
	{
		s_enRaw[i] = raw[i];
		g_energyStats[0].v[i] = raw[i] + s_enOff[i];
	}
}

#ifdef CE_SOFT_LOG
/* The counters in the log (build option CE_SOFT_LOG): once after a start
 *   hh:mm:ss,EN0,same,saved0..5,dsp0..5   block 0 as loaded from the EEPROM and what the DSPs came back with
 * and then every minute
 *   hh:mm:ss,EN,dsp0..5,shown0..5         the DSPs' values and what the registers 0x218.. show
 * (0.01 kWh; 0 discharge, 1 charge, 2 bought, 3 sold, 4 generation, 5 load) */
static void CE_Energy_Log(void)
{
	static char line[176];
	static uint8_t first = 1;
	static uint32_t lastTick;
	uint32_t now = OSTime;
	char *p;
	uint8_t i;

	if (!s_enHave || now < 60UL * OS_TICKS_PER_SEC || CE_EvLog_NoCard())
		return;
	if (!first && now - lastTick < 60UL * OS_TICKS_PER_SEC)
		return;
	lastTick = now;
	if (first)
	{
		p = CE_Dec(CE_Str(line, "EN0,"), s_enLogSame, 0);
		for (i = 0; i < 6; i++)
			p = CE_Dec(CE_Str(p, ","), (int32_t)s_enLogSaved[i], 0);
		for (i = 0; i < 6; i++)
			p = CE_Dec(CE_Str(p, ","), (int32_t)s_enLogFirst[i], 0);
		first = 0;
	}
	else
	{
		p = CE_Str(line, "EN");
		for (i = 0; i < 6; i++)
			p = CE_Dec(CE_Str(p, ","), (int32_t)s_enRaw[i], 0);
		for (i = 0; i < 6; i++)
			p = CE_Dec(CE_Str(p, ","), (int32_t)g_energyStats[0].v[i], 0);
	}
	s_softLogWriting = 1;
	EventCsv_Add((const uint8_t *)line, (uint8_t)(p - line));
	s_softLogWriting = 0;
}
#endif

static volatile uint8_t s_epsCutEv;          /* lines to write, EPSCUT_EV_ */
enum {
	EPSCUT_EV_BEGUN      = 1,
	EPSCUT_EV_STOPPED    = 2,    /* the DSPs stopped EPS */
	EPSCUT_EV_OVER       = 4,    /* over without a stop */
	EPSCUT_EV_GRIDBACK   = 8,
	EPSCUT_EV_NOTSTARTED = 16
};
static void CE_EpsCut_Log(void);
static int CE_BatMsg_Step(int wrote);
static void CE_Act_Step(int wrote);
static void CE_Rr_Step(void);
static char *CE_Rr_LogText(char *p);
static char s_ceLine[128];                   /* the line being put together, for the three writers below, which
                                              * run one after another in Task09; not on its stack */

/* Hook in Task09 (calendar task), once a round before the exchange with the DSPs: Soft charge, the
 * restart reason, the EPS and battery lines, the CE log */
void CE_Task09_Step(void)
{
	uint8_t ev;

	CE_Rr_Step();
	CE_Soft_Run();
	ev = s_epsCutEv;
	CE_EpsCut_Log();
	CE_Act_Step(CE_BatMsg_Step(s_epsCutEv != ev));   /* one line to the card a round */
#ifdef CE_SOFT_LOG
	CE_Soft_Log();
	CE_Energy_Log();
#endif
}

/* ---- battery to 0 A before the controller restarts ----
 *
 * During a software update the ARM controller is away for a while: five seconds of message,
 * then the boot loader programs the flash, then the start-up. The DSPs go on with the last
 * values they were given, so the battery keeps charging or discharging with nobody passing
 * on what the BMS says (the original does nothing about it). Before the restart the current
 * limits sent to the DSPs are therefore set to 0, the same way a cell protection block does
 * it, and sent three times. After the restart the limits come back by themselves: the
 * start-up begins at 0 and follows the battery's frames again.
 * Used by Software Update (SD card and serial), and by Reboot Device. */

static int16_t CE_BatteryPowerW(void);      /* defined below, after g_invStatus */
static int CE_Wifi_ReadBusy(void);           /* Wi-Fi Module, further down */

/* Give the update flag back and leave the link to the DSPs quiet. The DSP update that may
 * follow uses the same serial port. With the flag set no new exchange starts; one that the
 * calendar task has under way is given up to a second to finish (g_sysFlags.b0.busy is set
 * for the duration of an exchange). The original does not
 * wait here at all: there, "Start Update" can fall into a running exchange. */
static void CE_LinkQuiet(uint8_t wasBusy)
{
	uint8_t i;

	if (wasBusy)
		SF_SET(b5, serviceHold, 1);          /* under the lock: other tasks write bits of byte 5 */
	for (i = 0; i < 100 && (SYS_FLAGS_NOW.b0.byte & SYSF_B0_BUSY); i++)
		OSTimeDly(1);
}

/* ---- Software Update screen: two hints, text only ----
 *
 * Rows of that screen:  0      "Start Update"; after a DSP failure the note takes its place
 *                       1      second line of that note, otherwise empty
 *                       2, 3   DSP1, DSP2: progress, then result (one row higher than the vendor's)
 *                       4      ARM
 *                       5      empty
 *                       6..8   what to do when the screen stays dead after the restart
 * Seen on an inverter: after an update the screen stayed dead, and a short off-and-on did not
 * help; with AC and battery both off for 5 minutes the same device started normally. The
 * moment to say so is while the user is watching this screen.
 * Nothing here waits for a key or changes what the update does: a wait in the middle of an
 * update would be one more way to leave the inverter half updated. */
void CE_Update_DrawHint(void)
{
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, "Screen dead after update?", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 7, "Turn off BOTH AC and BAT,", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 8, "wait 5 minutes, turn on.", 0);
}

/* After the DSP part, when a DSP reported a failure (not when its file was just missing) */
void CE_Update_DspFailNote(void)
{
	LCD_DrawText(0, 0, "                           ", 0);   /* "Start Update" has done its job */
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, "DSP failures are common:", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 1, "run the same update again", 0);
}

#define CE_NO_ROW 9                          /* row >= this: say nothing on the screen */

/* wait != 0: stay until the DSPs report a battery power of (almost) zero (at least 3 s, at
 * most 20 s) and say so on LCD row `row`, so that the restart does not rely on the DSPs
 * acting on the first frame. While this task sleeps, the calendar task goes on exchanging
 * with the DSPs once a second (with 0 A, see CE_Prot_Clamp) and refreshes the readings.
 * The serial update passes wait = 0: the tool at the other end has its own time-outs. */
void CE_BatteryIdleBeforeReset(uint8_t wait, uint8_t row)
{
	uint8_t i, calm = 0;
	int16_t w;
	uint8_t wasBusy = g_stateFlags.b5.serviceHold;

	/* "Start Update" sets the update flag (serviceHold, state byte 5, bit 3) before anything else, and
	 * ILink_Exchange does nothing while it is set: the first version of this function sent
	 * its 0 A into the void. The flag is taken away for the time this function talks to the
	 * DSPs and put back afterwards. (It also switches off the 60 s idle restart; that
	 * restart is held off anyway by every frame sent to the DSPs.) */
	if (CE_InEps())                          /* leave the backup supply alone */
		return;
	s_idleForReset = 1;                      /* first: from here on no daily restart (CE_RestartHeld) */
	SF_SET(b5, serviceHold, 0);
	for (i = 0; i < 3; i++)
	{
		ILink_Exchange();
		OSTimeDly(20);
	}
	if (!wait)
	{
		CE_LinkQuiet(wasBusy);
		return;
	}
	if (row < CE_NO_ROW)
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, "Stopping battery current", 0);
	for (i = 0; i < 20 && (calm < 2 || i < 3 || CE_Wifi_ReadBusy()); i++)   /* also a Wi-Fi read to its end (AT+ENTM), see CE_RestartHeld */
	{
		OSTimeDly(OS_TICKS_PER_SEC);
		w = CE_BatteryPowerW();
		calm = (w > -50 && w < 50) ? (uint8_t)(calm < 200 ? calm + 1 : calm) : 0;   /* two readings in a row */
	}
	if (row < CE_NO_ROW)
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, calm >= 2 ? "Battery current is zero " : "Battery current not zero", 0);
	CE_LinkQuiet(wasBusy);
}

/* ---- no EPS while the discharge current is held at 0 A ----
 *
 * Seen on an inverter: Pause Battery Current on, then the AC breaker opened. The DSPs went
 * to EPS (backup) operation, which has to run from the battery, with a discharge limit of
 * 0 A, and ended in a permanent fault that only a power cycle cleared.
 * So whenever this firmware holds the discharge limit at 0 A (pause, the 0 A before a
 * restart, a low-cell block, a battery that stopped answering), the EPS setting passed to
 * the DSPs in the same frame is "disabled", whatever the user's setting is: without the
 * grid the inverter then waits instead of trying to supply the house. When the hold ends,
 * EPS stays off for 15 more seconds, because the limit climbs back in steps of 10 A per
 * second and EPS must not start against a limit that is still close to 0.
 * A limit of 0 A that the battery itself reports is not touched: that is the original's
 * business. The vendor's firmware has a rule of the same kind: in Passive mode, where an
 * external controller can order standby, the EPS setting cannot be switched on. */
#define EPS_HOLD_TICKS (15UL * OS_TICKS_PER_SEC)

static volatile uint8_t s_disZeroNote;       /* set by ILink_Exchange: it put the limits to 0 itself */
static volatile uint8_t s_disZeroNow;        /* the frame being built has a forced 0 A */
static uint16_t s_capChg, s_capDis;          /* the most CE_Prot_Clamp allowed; set by it before every CE_Prot_Latch */
static volatile uint8_t s_disZeroSeen;       /* ... and there has been one since the start */
static volatile uint32_t s_disZeroTick;      /* OSTime of the last such frame */

/* Called by ILink_Exchange when it sets the limits to 0 A itself (battery communication fault) */
void CE_NoteDischargeZero(void)
{
	s_disZeroNote = 1;
}

/* Called by ILink_Exchange for the EPS byte of the frame; mode = the user's setting */
uint8_t CE_EpsModeForDsp(uint8_t mode)
{
	if (s_disZeroNow || s_epsCutHold)            /* s_epsCutHold: a low cell has stopped EPS, see CE_SocForDsp */
		return SETTING_OFF;                             /* disabled */
	if (s_disZeroSeen)
	{
		/* also while the limit has not come back at all: after a low-cell block the battery
		 * may have fallen silent, and then nothing raises the limit again */
		if (OSTime - s_disZeroTick < EPS_HOLD_TICKS || g_bmsDischgLimitActive == 0)
			return SETTING_OFF;
		s_disZeroSeen = 0;
	}
	return mode;
}

/* ---- a low cell while EPS (backup) runs: the DSPs stop the backup supply themselves ----
 *
 * In running EPS nothing is forced to 0 A (see CE_InEps): the discharge limit is the DSPs' current
 * limit, and a load they cannot limit ends in a fault. So a low cell did not stop the discharge
 * there. The DSPs have their own clean stop for EPS, though: Sofar's "discharge depth" for EPS.
 * Their rule (DSPM, firmware/docs/dsp.md): discharging is refused once SOC + off-grid depth < 101
 * has held for 2500 passes of 20 ms (50 s); a refusal takes the "discharge" request away, and
 * the EPS state then goes to Standby, the same way it does when the depth is reached. The SOC is
 * the one this controller sends, and the DSPs use it for nothing else but the two refusals.
 * So while the low-cell block holds and the DSPs report EPS, the SOC in the frame is 0. The
 * discharge limit is not touched. About 50 s later the DSPs are in Standby; from then on this is
 * the case that existed before: CE_InEps() is false, the block holds the limit at 0 A and EPS is
 * reported as disabled (CE_EpsModeForDsp).
 * EPS stays disabled until the grid has been back (s_epsCutHold), not only until the block ends:
 * without its load a cell recovers within minutes, and EPS would start again, pull the cell down
 * again, stop again, on and on. The block itself ends by its own rule (30 minutes after the last
 * low reading and the cell 100 mV over the limit); the battery may be charged all the time.
 * A restart of the controller (Reboot Device, an update) forgets the hold.
 * What the user and an RS485 client see stays true: only the value in the frame changes, and the
 * DSPs' echo of it, which is Modbus register 0x210, is put right (CE_SocEcho).
 * Sofar's daily restart waits while the hold is on (CE_RestartHeld).
 * Four lines go to the event log of the SD card, whatever the setting "SD Card Event Log"
 * says: when it begins, when the DSPs have stopped, when it is over without a stop, when the grid
 * is back and EPS is allowed again, when EPS was not started at all. */
#define EPSCUT_ECHO_TICKS (10UL * OS_TICKS_PER_SEC)
#define EPSCUT_GRID_V     1500               /* 0.1 V */
#define EPSCUT_GRID_N     10

static volatile uint8_t s_epsCutSeen;        /* there has been one: the DSPs' echo may still be 0 */
static volatile uint32_t s_epsCutTick;       /* OSTime when SOC 0 was first sent */
static volatile uint32_t s_epsCutEndTick;    /* ... and when the real one went out again */
static volatile uint16_t s_epsCutSecs;       /* how long SOC 0 was sent */
static uint8_t s_epsGridOk;                  /* exchanges in a row with grid voltage, while that hold is on */
static uint8_t s_epsGridLow;                 /* exchanges in a row without grid voltage, EPS wanted, the low-cell block on */

/* CE_Prot_Clamp, every exchange: eps = the DSPs report EPS operation */
static void CE_EpsCut_Update(uint8_t eps)
{
	uint8_t cut = (uint8_t)(eps && s_protDisBlock);

	if (cut && !s_epsCut)
	{
		s_epsCutTick = OSTime;
		s_epsCutEv |= EPSCUT_EV_BEGUN;
		g_ilinkSetIdx = 2;                       /* this frame carries the SOC */
	}
	else if (!cut && s_epsCut)
	{
		s_epsCutSecs = (uint16_t)((OSTime - s_epsCutTick) / OS_TICKS_PER_SEC);
		s_epsCutEv |= (!eps && s_protDisBlock) ? EPSCUT_EV_STOPPED : EPSCUT_EV_OVER;
		s_epsCutEndTick = OSTime;
		s_epsCutSeen = 1;
		g_ilinkSetIdx = 2;                       /* the battery's SOC again, in this frame */
	}
	s_epsCut = cut;
	if (s_epsCutEv & EPSCUT_EV_STOPPED)
	{
		s_epsCutHold = 1;
		s_epsGridOk = 0;
	}
	/* The grid goes away while the low-cell block holds (seen on an inverter: charged a little after a
	 * stop, then the breaker opened again): EPS is disabled by the block, the DSPs go to Fault with
	 * the grid faults and the screen said nothing more. The same hold, so that the home screen names
	 * the reason, the event log has a line and EPS does not start when the block ends without the grid. */
	if (!eps && s_protDisBlock && !s_epsCutHold && g_epsMode == SETTING_ON && (SYS_FLAGS_NOW.b0.byte & SYSF_B0_DSP_READY)
		&& g_invStatus.gridV < EPSCUT_GRID_V)
	{
		if (++s_epsGridLow >= EPSCUT_GRID_N)
		{
			s_epsCutHold = 1;
			s_epsGridOk = 0;
			s_epsCutEv |= EPSCUT_EV_NOTSTARTED;
		}
	}
	else
		s_epsGridLow = 0;
	if (s_epsCutHold && !eps)
	{
		/* the grid is back: 150.0 V or more (the DSPs' own threshold for "no grid") in 10 exchanges in a row */
		if (g_invStatus.gridV >= EPSCUT_GRID_V)
		{
			if (++s_epsGridOk >= EPSCUT_GRID_N)
			{
				s_epsCutHold = 0;
				s_epsCutEv |= EPSCUT_EV_GRIDBACK;
			}
		}
		else
			s_epsGridOk = 0;
	}
}

/* DailyRestart_Held: Sofar restarts the controller once a day, the first time the inverter is in
 * Standby. After a stop of EPS for a low cell that would be right now, and the restart forgets
 * the hold: with the cell recovered (no load) EPS would start again at once. Not while the
 * hold is on.
 * Nor once CE_BatteryIdleBeforeReset has begun: the update flag (serviceHold) is then off
 * (taken away for the SD card update, never set for Reboot Device) for 20 s and more, and
 * the inverter is in Standby, the daily restart's own condition. A restart in those seconds
 * would skip the update that is about to start. Every caller ends in a restart of its own,
 * so s_idleForReset is never taken back.
 * Nor while Module Details reads the Wi-Fi module (CE_Wifi_ReadBusy): the module is in its AT command
 * mode then, and a restart in the middle would leave it there (app and cloud silent until the next
 * read). The hold ends at the latest 10 s after the read last made progress. */
int CE_RestartHeld(void)
{
	return s_epsCutHold || s_idleForReset || CE_Wifi_ReadBusy();
}

/* ILink_Exchange: the SOC for the DSPs; soc = the battery's */
uint16_t CE_SocForDsp(uint16_t soc)
{
	return s_epsCut ? 0 : soc;
}

/* ILink_Exchange, after the reply: register 0x210 is the DSPs' echo of the SOC they were sent */
void CE_SocEcho(void)
{
	if (s_epsCut || (s_epsCutSeen && OSTime - s_epsCutEndTick < EPSCUT_ECHO_TICKS))
		INFO_REG(INFOREG_SOC) = g_invStatus.soc;
	else
		s_epsCutSeen = 0;
}

/* Hook in ILink_Exchange, before the limits are put into the frame for the DSPs: the original
 * moves the active limits back towards the battery's values once a second, so a block is
 * applied again here every time. */
void CE_Prot_Clamp(void)
{
	uint8_t forced = s_disZeroNote;
	uint8_t eps = (uint8_t)CE_InEps();           /* EPS operation: the discharge limit is left alone */
	/* read once: the menu (Task06) may switch it in between. A rest gives way to Sofar's charge after
	 * 24 h of standby, as the Cell Temp hold does (CE_Temp_GivesWay): held at 0 A, that charge never ran
	 * its 5 minutes, and discharging stayed blocked, every Passive command BUSY, while the rest waited for
	 * the SOC to fall. Only here: the rest goes on, and the screens and 0x127E still say 0 A. */
	uint16_t soft = s_softRest && CE_Force_24hCharge() ? SOFT_NONE : CE_Soft_Limit();
	uint32_t tempTick = s_tempTick;             /* before OSTime: a frame 0x373 arriving meanwhile cannot wrap the age */
	uint32_t cellTick = s_protCellTick;         /* the same for the cell voltages */
	uint8_t aside;

	uint16_t capChg = soft, capDis = 0xFFFF;    /* what this clamp allows, for CE_Prot_Latch */

	s_disZeroNote = 0;
	if (soft < g_bmsChgLimitActive)             /* Soft charge: a level, or the rest; what follows may lower it further */
		g_bmsChgLimitActive = soft;
	/* no cell data: the function stands aside; tested also while paused, so that a block does not
	 * outlive its data there (0x1278, the log) */
	aside = (uint8_t)(!s_protOn || g_bms.type != BATTYPE_PYLON || !s_protCellSeen || OSTime - cellTick > PYL_STALE);
	if (aside)
	{
		s_protChgBlock = s_protDisBlock = 0;
		s_protChgCount = s_protDisCount = 0;     /* and a new block needs its own PROT_CONFIRM readings */
	}
	if (s_idleForReset || s_pauseOn)             /* see CE_BatteryIdleBeforeReset, Pause Battery Current */
	{
		g_bmsChgLimitActive = capChg = 0;
		if (!eps)
		{
			g_bmsDischgLimitActive = capDis = 0;
			forced = 1;
		}
	}
	else if (!aside)
	{
		if (s_protChgBlock)
			g_bmsChgLimitActive = capChg = 0;
		if (s_protDisBlock && !eps)
		{
			g_bmsDischgLimitActive = capDis = 0;
			forced = 1;
		}
	}
	if (forced)
	{
		s_disZeroTick = OSTime;
		s_disZeroSeen = 1;
	}
	/* Cell Temp protections: charging only, also in EPS operation; outside the chain above (its own
	 * switch, its own data) */
	if (!s_tempOn || g_bms.type != BATTYPE_PYLON || !s_tempSeen || OSTime - tempTick > PYL_STALE)
		s_tempChg = s_tempCount = 0;            /* no temperatures: the function stands aside */
	else if (CE_ChgHeldByTemp())
		g_bmsChgLimitActive = capChg = 0;
	s_capChg = capChg;
	s_capDis = capDis;
	s_disZeroNow = forced;
	s_softNonZero = CE_Soft_Count(s_softNonZero, capChg != 0 && g_bmsChgLimitActive != 0);   /* not a raise by the CAN interrupt during a hold */
	CE_EpsCut_Update(eps);
}

/* The limits and the set of the frame to the DSPs (src/app/ilink_exchange.c), read once with
 * interrupts out, after CE_Prot_Clamp. The CAN interrupt moves the limits towards the battery's
 * request (Bms_SetCurrentLimits, up to 10 A a frame): between the clamp and the frame it could lift
 * a 0 A hold for one frame, and a 16-bit limit read in two halves could tear. So the frame takes the
 * value now, but never more than the clamp allowed. The set index: read once and stepped here; an
 * interrupt that sets it (the charge limit or the SOC next) is then kept for the next frame. */
uint8_t CE_Prot_Latch(uint16_t *chg, uint16_t *dis)
{
	uint8_t set;

	OS_ENTER_CRITICAL();
	*chg = g_bmsChgLimitActive < s_capChg ? g_bmsChgLimitActive : s_capChg;
	*dis = g_bmsDischgLimitActive < s_capDis ? g_bmsDischgLimitActive : s_capDis;
	set = g_ilinkSetIdx > 2 ? 0 : g_ilinkSetIdx;
	g_ilinkSetIdx = (uint8_t)(set + 1);
	OS_EXIT_CRITICAL();
	return set;
}

/* 1 while the inverter runs in EPS (backup) operation: state 5 of the DSPs. In that state
 * the house is supplied from the battery, and this firmware never forces the discharge
 * current to 0 A: on an inverter, EPS against a limit of 0 A ended in a permanent fault.
 * So in EPS operation: no pause, no 0 A before a reboot or update, no 0 A for the low-cell block
 * (a low cell stops EPS through SOC 0 to the DSPs, CE_SocForDsp), no 0 A for a silent battery (it
 * gets the configured maxima, as in the vendor's firmware, in the same frame as the fault the DSPs
 * take as ID52: their EPS state checks faults first and stops, firmware/docs/dsp.md). The DSPs also
 * stop EPS by the SOC and the off-grid discharge depth, and below the min discharge voltage. */
int CE_InEps(void)
{
	return g_invStatus.state == INVSTATE_EPS;
}

/* battery power as the DSPs report it, W, + = charging (the inverter's AC power, register 0x214) */
static int16_t CE_BatteryPowerW(void)
{
	return g_invStatusNow.invPower;
}

/* SD Card Event Log: bit 7 of the status byte 0x46 = no SD card */
static int CE_EvLog_NoCard(void)
{
	return (g_invStatusNow.armFaults.w & ARMFAULT_SD) != 0;
}

/* Task09: the event log lines of "a low cell while EPS runs", one a round */
static void CE_EpsCut_Log(void)
{
	char *const line = s_ceLine;
	uint8_t ev = s_epsCutEv, bit;
	uint8_t b[8];
	uint16_t cmin = 0;
	char *p;

	if (!ev || OSTime < 60UL * OS_TICKS_PER_SEC)   /* not in the first minute, see CE_Soft_Log */
		return;
	bit = (ev & EPSCUT_EV_BEGUN) ? EPSCUT_EV_BEGUN : (ev & EPSCUT_EV_STOPPED) ? EPSCUT_EV_STOPPED
		: (ev & EPSCUT_EV_OVER) ? EPSCUT_EV_OVER : (ev & EPSCUT_EV_NOTSTARTED) ? EPSCUT_EV_NOTSTARTED : EPSCUT_EV_GRIDBACK;
	OS_ENTER_CRITICAL();
	s_epsCutEv &= (uint8_t)~bit;
	OS_EXIT_CRITICAL();
	if (CE_EvLog_NoCard())
		return;
	if (CE_Cells_Get(b, 0))                  /* else 0.000 V: no fresh plausible reading */
		cmin = U16(b, 0);
	if (bit == EPSCUT_EV_BEGUN)
	{
		p = CE_Str(CE_Dec(CE_Str(line, "CE EPS low cell "), cmin, 3), "V: SOC 0 to DSPs, is ");
		p = CE_Dec(p, g_invStatus.soc, 0);
	}
	else if (bit == EPSCUT_EV_STOPPED)
	{
		p = CE_Str(CE_Dec(CE_Str(line, "CE EPS stopped by DSPs after "), s_epsCutSecs, 0), "s, cell ");
		p = CE_Str(CE_Dec(p, cmin, 3), "V");
	}
	else if (bit == EPSCUT_EV_OVER)
	{
		p = CE_Str(CE_Dec(CE_Str(line, "CE EPS low cell over after "), s_epsCutSecs, 0), "s, no stop, cell ");
		p = CE_Str(CE_Dec(p, cmin, 3), "V");
	}
	else if (bit == EPSCUT_EV_NOTSTARTED)
	{
		p = CE_Str(CE_Dec(CE_Str(line, "CE EPS not started: low cell block, cell "), cmin, 3), "V");
	}
	else
	{
		p = CE_Str(CE_Dec(CE_Str(line, "CE EPS allowed again: grid back, cell "), cmin, 3), "V");
	}
	s_ceForceLog = 1;
	EventCsv_Add((const uint8_t *)line, (uint8_t)(p - line));
	s_ceForceLog = 0;
}

/* ---- the battery's own protection messages ----
 *
 * CE_MODIFIED (added). Frame 0x359 (battery type PYLON) says in bytes 0..1 that a module protects
 * itself. Sofar's firmware puts most of it on its Event List and the red LED, over voltage nowhere, and
 * the home screen says nothing. Here it is named on row 1 of the home screen and on Module State, and
 * the red LED is on with it (CE_BatMsg_Shown);
 * one line goes to the event log of the SD card when it comes and one when it has ended, whatever
 * the setting "SD Card Event Log" says. Display and logging only: nothing that goes to the DSPs, and
 * nothing of Sofar's but the LED (Event List, register 0x23D), depends on it.
 * The warnings (bytes 2..3) are left out: they come and go with every charge.
 * - A message stays on the screens until its bit has been clear for BATMSG_SHOW_TICKS, and for the log
 *   until BATMSG_CLEAR_TICKS: a Pylontech ends its over voltage with the first ampere of discharge, and
 *   the text would blink and the log fill up.
 * - "Battery 5: over voltage": the module, when the battery names it (CE_BatMsg_Module).
 * - No 0x359 for PYL_STALE: the messages end ("no data from battery").
 * - Another battery type (type 5 has other bits in 0x359): all forgotten, no line.
 * - At most BATMSG_PER_HOUR messages an hour go to the card, then one line that says so.
 * All of it is written by the calendar task only; the display reads. */
#define BATMSG_N           7
#define BATMSG_SHOW_TICKS  (10UL * OS_TICKS_PER_SEC)
#define BATMSG_CLEAR_TICKS (30UL * OS_TICKS_PER_SEC)
#define BATMSG_PER_HOUR    10

/* in the order of importance: the first that is on is the one on the screens */
static const struct {
	uint16_t bit;                            /* in 0x359 bytes 0..1 */
	uint8_t pos[2];                          /* its 2-bit fields in a module's word, 0x37A / 37C / 37E */
	const char *text, *log;
} k_batMsg[BATMSG_N] = {
	{ 0x0800, { 18, 22 }, "internal fault", "internal fault" },
	{ 0x0002, { 2, 2 }, "over voltage", "over voltage" },
	{ 0x0004, { 4, 4 }, "under voltage", "under voltage" },
	{ 0x0008, { 6, 6 }, "too hot", "too hot" },
	{ 0x0010, { 8, 8 }, "too cold", "too cold" },
	{ 0x0080, { 14, 20 }, "over current", "discharge over current" },
	{ 0x0100, { 16, 16 }, "over current", "charge over current" },
};

static struct {
	uint32_t since, last;                    /* OSTime when the bit came / was last seen set */
	uint8_t hour, min;                       /* the clock when it came, BCD */
	uint8_t mod;                             /* the module, counted from 1 (the master); 0 = not known */
	uint32_t modTick;                        /* OSTime when the battery last named it */
	uint8_t end[3];                          /* the clock when it was last seen set: h, m, s, BCD */
} s_batMsg[BATMSG_N];
static volatile uint8_t s_batMsgOn;          /* bit n: message n is on, for the log (read by firmware/tools/releasetest.py) */
static uint8_t s_batMsgLogged;               /* bit n: its first line is on the card, the second is not */
static uint8_t s_batMsgLost;                 /* bit n: it ended because the battery went silent */

/* Hook in Task11: the red LED is on while a message is on the home screen */
int CE_BatMsg_Shown(void)
{
	return s_batMsgShow != 0;
}

/* the index of the message for the screens, BATMSG_N = none */
static uint8_t CE_BatMsg_First(void)
{
	uint8_t on = s_batMsgShow, i;            /* one read */

	for (i = 0; i < BATMSG_N && !(on >> i & 1); i++)
		;
	return i;
}

/* The module that has message i, 0 = the battery does not say. Pylontech's extended set names up to three
 * modules with an alarm or a protection (read from the US5000's V2.3, docs/batteries/pylontech-can-protocol.md):
 * 0x37A, 0x37C, 0x37E the state, 2-bit fields, 1 = active; 0x37B, 0x37D, 0x37F where, text "GGMM" in hex
 * (CE_Pyl_Where). The first one with this message; only of a single stack (group 01). Not from a
 * Pace BMS or older Pylontech firmware.
 * BATMSG_WAIT while a burst is arriving (0x359 is its first frame, 0x37F its last): the state and the
 * place of two bursts would name the wrong module. */
#define BATMSG_WAIT 0xFF
static uint8_t CE_BatMsg_Slots(uint8_t i);

static uint8_t CE_BatMsg_Module(uint8_t i)
{
	uint32_t first = s_pyl359Tick, last = s_pyl37FTick;
	uint8_t m;

	if (!s_pylLen[PF_37F] || OSTime - last > PYL_STALE)
		return 0;
	if ((int32_t)(last - first) < 0)
		return BATMSG_WAIT;
	m = CE_BatMsg_Slots(i);
	return first == s_pyl359Tick && last == s_pyl37FTick ? m : BATMSG_WAIT;
}

static uint8_t CE_BatMsg_Slots(uint8_t i)
{
	uint8_t b[8], k, n, m, c;
	uint32_t w;

	for (k = PF_37A; k < PF_37F; k += 2)
	{
		if (!CE_Pyl_Get(k, b))
			continue;
		w = U16(b, 0) | (uint32_t)U16(b, 2) << 16;
		if ((w >> k_batMsg[i].pos[0] & 3) != 1 && (w >> k_batMsg[i].pos[1] & 3) != 1)
			continue;
		if (!CE_Pyl_Get((uint8_t)(k + 1), b) || b[0] != '0' || b[1] != '1')
			continue;
		for (n = 2, m = 0; n < 4; n++)
		{
			c = b[n];
			c = c >= '0' && c <= '9' ? (uint8_t)(c - '0') : c >= 'A' && c <= 'F' ? (uint8_t)(c - 'A' + 10) : 0xFF;
			if (c == 0xFF)
				break;
			m = (uint8_t)(m * 16 + c);
		}
		if (n == 4 && m >= 1 && m <= 99)
			return m;
	}
	return 0;
}

/* "Battery: over voltage", "Battery 5: over voltage"; returns its number (index + 1), 0 = no message. line: 28 bytes */
static int CE_BatMsg_Line(char *line)
{
	uint8_t i = CE_BatMsg_First(), mod;
	char *p;

	if (i == BATMSG_N)
		return 0;
	p = CE_Str(line, "Battery");
	mod = s_batMsg[i].mod;                   /* one read */
	if (mod)
		p = CE_Dec(CE_Str(p, " "), mod, 0);
	/* with two digits "internal fault" would touch the pylon of the home screen */
	*CE_Str(CE_Str(p, ": "), i == 0 && mod > 9 ? "module fault" : k_batMsg[i].text) = 0;
	return i + 1;
}

static char *CE_Bcd2(char *p, uint8_t v)
{
	*p++ = (char)('0' + (v >> 4));
	*p++ = (char)('0' + (v & 15));
	return p;
}

/* "since 14:05 (16 min)", from 120 minutes on "(2 h)"; n: what CE_BatMsg_Line returned */
static void CE_BatMsg_Since(char *line, int n)
{
	uint8_t i = (uint8_t)(n - 1);
	uint32_t mins = (OSTime - s_batMsg[i].since) / (60UL * OS_TICKS_PER_SEC);
	char *p;

	p = CE_Bcd2(CE_Str(line, "since "), s_batMsg[i].hour);
	p = CE_Str(CE_Bcd2(CE_Str(p, ":"), s_batMsg[i].min), " (");
	p = CE_Str(CE_Dec(p, (int32_t)(mins < 120 ? mins : mins / 60), 0), mins < 120 ? " min)" : " h)");
	*p = 0;
}

/* one line to the card, if there is one to write; 1 = a line was written */
static int CE_BatMsg_Log(void)
{
	char *const line = s_ceLine;
	static uint32_t hourTick;                /* the start of the hour that is counted */
	static uint8_t count, full;              /* messages in it; the line "more not logged" is written */
	uint8_t b[8], i, on = s_batMsgOn;
	uint8_t todo = on ^ s_batMsgLogged;
	uint32_t now, tick;
	char *p;

	tick = s_pyl37FTick;                     /* before OSTime, see CE_BatMsg_Step */
	now = OSTime;
	/* a battery that names the module does so a moment after 0x359: wait for it, 3 s at most */
	if (s_pylLen[PF_37F] && now - tick <= PYL_STALE)
		for (i = 0; i < BATMSG_N; i++)
			if ((todo & on) >> i & 1 && !s_batMsg[i].mod && now - s_batMsg[i].since < 3UL * OS_TICKS_PER_SEC)
				todo &= (uint8_t)~(1 << i);
	if (!todo || now < 60UL * OS_TICKS_PER_SEC || CE_EvLog_NoCard())   /* not in the first minute, see CE_Soft_Log */
		return 0;
	if (now - hourTick >= 3600UL * OS_TICKS_PER_SEC)
	{
		hourTick = now;
		count = full = 0;
	}
	if (count >= BATMSG_PER_HOUR && !(todo & s_batMsgLogged))   /* only new ones are left */
	{
		if (full)
			return 0;
		full = 1;
		p = CE_Str(line, "CE battery messages: more not logged for now");
	}
	else
	{
		/* an end first: it is always written, its beginning was counted */
		if (todo & s_batMsgLogged)
			todo &= s_batMsgLogged;
		for (i = 0; !(todo >> i & 1); i++)
			;
		p = CE_Str(line, "CE battery ");
		if (s_batMsg[i].mod)
			p = CE_Str(CE_Dec(p, s_batMsg[i].mod, 0), " ");
		p = CE_Str(p, k_batMsg[i].log);
		if (on >> i & 1)
		{
			if (s_batMsg[i].since < 20UL * OS_TICKS_PER_SEC)   /* may have been on before the restart */
				p = CE_Str(p, " (at start)");
			else if (now - s_batMsg[i].since > 15UL * OS_TICKS_PER_SEC)   /* written late: first minute, no card, the limit */
			{
				p = CE_Bcd2(CE_Str(p, " (since "), s_batMsg[i].hour);
				p = CE_Str(CE_Bcd2(CE_Str(p, ":"), s_batMsg[i].min), ")");
			}
			p = CE_Str(p, ":");
			if (CE_Cells_Get(b, 0))
			{
				p = CE_Dec(CE_Str(p, " cells "), U16(b, 0), 3);
				p = CE_Str(CE_Dec(CE_Str(p, " "), U16(b, 2), 3), "V, ");
				p = CE_Dec(p, (int32_t)U16(b, 4) - KELVIN_0C, 0);
				p = CE_Str(CE_Dec(CE_Str(p, " "), (int32_t)U16(b, 6) - KELVIN_0C, 0), "C,");
			}
			if (CE_Pyl_Get(PF_356, b))
				p = CE_Str(CE_Dec(CE_Str(p, " "), S16(b, 2), 1), "A,");
			if (CE_Pyl_Get(PF_355, b))
				p = CE_Dec(CE_Str(p, " SOC "), U16(b, 0), 0);
			s_batMsgLogged |= (uint8_t)(1 << i);
			count++;
		}
		else
		{
			/* the line is written 30 s after the end: it names the time */
			p = CE_Str(p, s_batMsgLost >> i & 1 ? ": no data from battery since " : " ended ");
			p = CE_Bcd2(p, s_batMsg[i].end[0]);
			p = CE_Bcd2(CE_Str(p, ":"), s_batMsg[i].end[1]);
			p = CE_Bcd2(CE_Str(p, ":"), s_batMsg[i].end[2]);
			p = CE_Dec(CE_Str(p, " after "), (int32_t)((s_batMsg[i].last - s_batMsg[i].since) / OS_TICKS_PER_SEC), 0);
			p = CE_Str(p, "s");
			s_batMsgLogged &= (uint8_t)~(1 << i);
		}
	}
	s_ceForceLog = 1;
	EventCsv_Add((const uint8_t *)line, (uint8_t)(p - line));
	s_ceForceLog = 0;
	return 1;
}

/* Task09, about once a second. wrote = another line (CE_EpsCut_Log) went to the card in this
 * round; returns the same for the next writer */
static int CE_BatMsg_Step(int wrote)
{
	uint8_t b[8], i, m, mod, on = s_batMsgOn, show = 0, live = 0;
	uint32_t tick = s_pyl359Tick;            /* before OSTime: a frame arriving meanwhile cannot wrap the age */
	uint32_t now = OSTime;
	uint16_t bits = 0;
	int fresh;

	if (g_bms.type != BATTYPE_PYLON)
	{
		s_batMsgOn = s_batMsgShow = s_batMsgLogged = 0;
		return wrote;
	}
	fresh = CE_Pyl_Get(PF_359, b) && now - tick <= PYL_STALE;
	if (fresh)
		bits = U16(b, 0);
	for (i = 0; i < BATMSG_N; i++)
	{
		m = (uint8_t)(1 << i);
		if (bits & k_batMsg[i].bit)
		{
			live |= m;
			if (!(on & m))
			{
				/* its end is not on the card yet: it goes on, unless that was long ago (the card is out) */
				if ((s_batMsgLogged & m) && now - s_batMsg[i].last >= 120UL * OS_TICKS_PER_SEC)
					s_batMsgLogged &= (uint8_t)~m;
				if (!(s_batMsgLogged & m))
				{
					s_batMsg[i].since = now;
					s_batMsg[i].hour = g_clockBcd.hour;
					s_batMsg[i].min = g_clockBcd.min;
					s_batMsg[i].mod = 0;
				}
				s_batMsg[i].last = now;
				s_batMsg[i].end[0] = g_clockBcd.hour;
				s_batMsg[i].end[1] = g_clockBcd.min;
				s_batMsg[i].end[2] = g_clockBcd.sec;
				s_batMsgLost &= (uint8_t)~m;
				on |= m;
			}
			if (now - tick <= 3UL * OS_TICKS_PER_SEC)   /* not from an old frame of a battery gone silent */
			{
				s_batMsg[i].last = now;
				s_batMsg[i].end[0] = g_clockBcd.hour;
				s_batMsg[i].end[1] = g_clockBcd.min;
				s_batMsg[i].end[2] = g_clockBcd.sec;
				mod = CE_BatMsg_Module(i);
				if (mod && mod != BATMSG_WAIT)
				{
					s_batMsg[i].mod = mod;
					s_batMsg[i].modTick = now;
				}
				else if (!mod && now - s_batMsg[i].modTick >= 5UL * OS_TICKS_PER_SEC)
					s_batMsg[i].mod = 0;         /* it names another one, or none: no old number */
			}
		}
		else if ((on & m) && (!fresh || now - s_batMsg[i].last >= BATMSG_CLEAR_TICKS))
		{
			if (!fresh && (U16(b, 0) & k_batMsg[i].bit))   /* it was on in the last frame */
				s_batMsgLost |= m;
			on &= (uint8_t)~m;
		}
		if ((on & m) && now - s_batMsg[i].last < BATMSG_SHOW_TICKS)
			show |= m;
	}
	s_batMsgOn = on;
	s_batMsgShow = live ? live : show;       /* one that has ended does not hide one that is on */
	                                         /* after the times: the display reads them by it */
	return wrote || CE_BatMsg_Log();         /* one line to the card a round */
}

static void CE_LineCentered(uint8_t row, const char *s)
{
	char line[PYL_COLS + 1];
	uint8_t n = 0, i = 0, pad;

	while (s[n])
		n++;
	pad = n < PYL_COLS ? (PYL_COLS - n) / 2 : 0;
	while (i < pad)
		line[i++] = ' ';
	while (*s && i < PYL_COLS)
		line[i++] = *s++;
	while (i < PYL_COLS)
		line[i++] = ' ';
	line[i] = 0;
	LCD_DrawText(0, row, line, 0);
}

/* ---- why the inverter is in standby ----
 *
 * A standby that the Community Edition causes itself (pause, cell protection) says so on the
 * home screen. All other causes were silent: Sofar's rules, the battery's own limits, the work
 * mode. CE_Reason_Update finds the first one that applies, only in plain standby (state 0, no
 * countdown, link to the DSPs up), and CE_Home_DrawProt shows it on the row below the state.
 * One kind also appears while charging or discharging: Sofar doing that on its own initiative
 * (CE_Force_Find).
 * Display only: it reads, and changes nothing that goes to the DSPs.
 * The limits are taken from the battery's frame 0x351 and not from the active limits, because
 * the pause and the cell protection set those to 0 as well. Like the original, a frame whose
 * charge voltage is outside 30.0 .. 62.0 V is not believed. */

#define READY_TICKS (120UL * OS_TICKS_PER_SEC)

uint8_t g_ceEnergyRan;                       /* set by EnergyMode_Run (src/app/task07_energy.c) */
static uint8_t s_reason;                     /* s_reasonLine holds a reason */
static char s_reasonLine[40];

/* the battery's current limits, 0.1 A; 0 = not known (no PYLON, no fresh or valid frame) */
static int CE_Reason_Limits(uint16_t *chg, uint16_t *dis)
{
	uint8_t b[8];
	uint16_t v;
	uint32_t t = s_pyl351Tick;                   /* before OSTime: a frame arriving meanwhile cannot wrap the age */

	if (g_bms.type != BATTYPE_PYLON || !CE_Pyl_Get(PF_351, b) || OSTime - t > PYL_STALE)
		return 0;
	v = U16(b, 0);
	if (v < BMS_V_VALID_MIN || v > BMS_V_VALID_MAX)
		return 0;
	*chg = U16(b, 2);
	*dis = U16(b, 4);
	return 1;
}

/* Sofar charging (or discharging) a PYLON battery on its own initiative, EnergyMode_0:
 * - the low-battery rule (CE_Force_Rule): starts at 15 % SOC (Force charge at SOC) or below 46.6 V, 500 W, also
 *   from the grid, and goes on until 19 % SOC or above 49.6 V (OEM variant Trina: the two voltages only);
 * - after 24 hours in standby or fault, for about five minutes of running: 200 W charge, or
 *   200 W discharge above 94 % SOC. The selected work mode is bypassed meanwhile.
 * The "charge" flag is set by a time-of-use rule and by the scheduled ForceCharge as well.
 * 0 = none of it; 1 = charging, 2 = discharging, the text is in s_reasonLine. */

enum { FORCE_NONE = 0, FORCE_CHARGING = 1, FORCE_DISCHARGING = 2 };   /* the result */

static uint8_t CE_Force_Find(void)
{
	uint8_t gridChg = (SYS_FLAGS_NOW.b2.byte >> 5) & 1;   /* b2.forcedCharge */
	uint16_t soc = g_invStatusNow.soc, volt = g_invStatusNow.battV;
	char *p = s_reasonLine;

	if (g_bms.type != BATTYPE_PYLON || !CE_Force_OwnRules())
		return FORCE_NONE;
	if (CE_Force_24hRun())
	{
		if (gridChg)
		{
			*CE_Str(p, "24h standby: charging") = 0;
			return FORCE_CHARGING;
		}
		if (g_dspCmdMode == DSPCMD_DISCHARGE)
		{
			*CE_Str(p, "24h standby: discharging") = 0;
			return FORCE_DISCHARGING;
		}
		return FORCE_NONE;
	}
	if (!gridChg)
		return FORCE_NONE;
	if (soc <= s_fcSoc && g_oemTrina != 1)
		p = CE_Str(CE_Dec(CE_Str(p, "Force chrg: SOC "), soc, 0), "%");
	else if (volt < FORCE_VOLT_ON)
		p = CE_Str(CE_Dec(CE_Str(p, "Force chrg: "), volt, 1), "V");
	else if (volt > FORCE_VOLT_OFF || (soc >= CE_Force_SocOff() && g_oemTrina != 1))
		p = CE_Str(p, "Force chrg: ending");  /* with the next once-a-minute step */
	else if (g_oemTrina != 1)
		p = CE_Str(CE_Dec(CE_Str(p, "Force chrg until SOC "), CE_Force_SocOff(), 0), "%");
	else
		p = CE_Str(CE_Dec(CE_Str(p, "Force chrg until "), FORCE_VOLT_OFF, 1), "V");
	*p = 0;
	return FORCE_CHARGING;
}

static const char *CE_RunOnce_Reason(void);  /* Run Once, further down */
static int CE_RunOnce_HomeText(char *line);  /* Run Once, further down */

/* held = the Community Edition itself holds the battery (pause, cell block) */
static const char *CE_Reason_Find(uint8_t held)
{
	static uint32_t readyTick, lastTick;
	uint8_t flags = SYS_FLAGS_NOW.b2.byte;   /* one read: bit 5 forcedCharge, bit 6 dischargeBlocked */
	uint8_t gridChg = (flags >> 5) & 1, noDis = (flags >> 6) & 1;
	uint8_t mode = g_storageMode, cmd = g_dspCmdMode;
	uint16_t chgW = g_dspChargePowerW, disW = g_dspDischargePowerW;
	uint16_t soc = g_invStatusNow.soc;       /* the SOC Sofar's rules use */
	uint16_t depth = CE_Depth_OnGrid();      /* Discharge Depth (on-grid), %, as the rule uses it */
	uint8_t chg = cmd == DSPCMD_CHARGE || (gridChg && chgW);                  /* charging is asked for */
	uint8_t touHold = mode == WORKMODE_TIME_OF_USE && g_touNoRule == 0;           /* a time-of-use rule is active */
	uint16_t limChg = 1, limDis = 1;
	uint32_t now = OSTime;
	uint8_t lim = (uint8_t)CE_Reason_Limits(&limChg, &limDis);
	const char *r = 0;
	char *p;

	if ((g_invStatusNow.armFaults.w & ARMFAULT_BMS_COMM) && g_bms.type != BATTYPE_DEFAULT)
		r = "No data from battery";
	else if (!g_ceEnergyRan)                 /* Sofar's rules run once a minute */
		r = "Starting: up to 1 minute";
	else if (noDis && !gridChg && cmd != DSPCMD_CHARGE && !touHold && depth <= 100 && soc < 100 - depth)
	{
		p = CE_Dec(CE_Str(s_reasonLine, "DOD limit: SOC "), soc, 0);
		p = CE_Dec(CE_Str(p, "% < "), 100 - depth, 0);
		*CE_Str(p, "%") = 0;
		r = s_reasonLine;
	}
	else if (lim && limDis == 0 && !chg)
		r = "Battery: no discharging";
	else if (lim && limChg == 0 && chg)
		r = soc >= 99 ? "Battery full (100%)" : "Battery: no charging";
	else if (cmd == DSPCMD_DISCHARGE && g_bmsNow.maxDischargeA == 0)
		r = "Max Discharge(A) is 0";
	else if (chg && g_bmsNow.maxChargeA == 0)
		r = "Max Charge(A) is 0";
	else if (CE_Force_Find())
		r = s_reasonLine;
	else if (mode == WORKMODE_TIMING && cmd == DSPCMD_STANDBY)
		r = CE_Tm_OffNow() ? "Timing: window is OFF" : "Timing: outside windows";
	else if (mode == WORKMODE_TIMING && ((cmd == DSPCMD_DISCHARGE && disW == 0) || (cmd == DSPCMD_CHARGE && chgW == 0)))
		r = "Timing: power is 0 W";
	else if (touHold && noDis && !gridChg)
		r = "Time-of-use rule: hold";
	else if (mode == WORKMODE_PASSIVE && cmd == DSPCMD_STANDBY)
		r = "Passive: standby command";
	else if (mode == WORKMODE_RUN_ONCE && cmd == DSPCMD_STANDBY)
		r = CE_RunOnce_Reason();

	/* power is asked for, nothing above is in the way, and still standby after two minutes of
	 * looking (a pause in the refreshes of this screen starts them again) */
	if (r || held || now - lastTick > 5 * OS_TICKS_PER_SEC || (mode != WORKMODE_TIMING && mode != WORKMODE_PASSIVE && mode != WORKMODE_RUN_ONCE) || gridChg
		|| !((cmd == DSPCMD_DISCHARGE && disW && !noDis) || (cmd == DSPCMD_CHARGE && chgW)))
		readyTick = now;
	else if (now - readyTick >= READY_TICKS)
		r = "Ready, inverter waiting";
	lastTick = now;
	return r;
}

/* called with every refresh of the status line, before the rows are drawn */
static void CE_Reason_Update(uint8_t held)
{
	const char *r = 0;
	uint16_t state = g_invStatus.state;

	if (SYS_FLAGS_NOW.b0.byte & SYSF_B0_DSP_READY)   /* link to the DSPs up */
	{
		if (state == INVSTATE_STANDBY && g_invStatus.wait == 0)
			r = CE_Reason_Find(held);
		else if (state >= INVSTATE_CHECK_CHARGE && state <= INVSTATE_DISCHARGE && g_ceEnergyRan)   /* (check) charge 1, 2; discharge 3, 4 */
		{
			if (CE_Force_Find() == (state <= INVSTATE_CHARGE ? FORCE_CHARGING : FORCE_DISCHARGING))
				r = s_reasonLine;
		}
	}
	s_reason = r != 0;
	if (r && r != s_reasonLine)
		*CE_Str(s_reasonLine, r) = 0;
}

static char s_resumeText[28];            /* the "Resume" line on the screen, "" = none (read by
											firmware/tools/releasetest.py) */

static void CE_Home_DrawProt(void)
{
	static uint8_t shown;                    /* row 1 is ours */
	static uint32_t linkDownTick;            /* OSTime when the link to the DSPs was first seen down, 0 = it is up */
	char *line = s_resumeText;
	char *p;
	char now = CE_BlockNow(0);               /* only the block the state line above names */
	uint8_t low = now == 'L', high = now == 'H';
	uint32_t since, left;

	s_resumeText[0] = 0;

	/* The row above reads "Communicate Fail" while the DSPs do not answer. Seen on an inverter:
	 * that is how it starts after an update in which a DSP did not take its file, and running
	 * the update once more is the cure. Say so only when that has lasted 5 seconds: after every
	 * start, and longest after an update, the handshake with the DSPs takes a moment, and the hint
	 * showed up briefly on a healthy inverter. The flag is the one the row above uses; it belongs to the
	 * handshake at start-up, so a DSP that falls silent later does not bring up either line.
	 * It comes before the other texts of this row: nothing else matters in that state. */
	if (!(SYS_FLAGS_NOW.b0.byte & SYSF_B0_DSP_READY))
	{
		if (linkDownTick == 0)
			linkDownTick = (OSTime - 1) | 1;   /* never 0, never ahead of OSTime (then the 5 seconds were over at once) */
	}
	else
		linkDownTick = 0;
	/* An update that is still open (the first 45 s after one from the card, boot loader 2.0): a restart
	 * now installs from the card in the slot again, so it must stay in. First of all: it is short. */
	left = CE_UpdMark_Left();
	if (left)
	{
		*CE_Str(CE_Dec(CE_Str(line, "Keep SD card in: "), (int32_t)left, 0), " s") = 0;   /* 21 characters at most */
		CE_LineCentered(1, line);
		shown = 1;
		return;
	}
	if (linkDownTick)
	{
		if (OSTime - linkDownTick >= 5UL * OS_TICKS_PER_SEC)
		{
			*CE_Str(line, "Run firmware update again") = 0;
			CE_LineCentered(1, line);
			shown = 1;
			return;
		}
	}
	if (s_epsCut || s_epsCutHold)            /* a low cell while EPS runs: the DSPs are about to stop; then: no EPS until the grid is back */
	{
		*CE_Str(line, s_epsCut ? "Low cell: EPS stops" : "Low cell: no EPS") = 0;
		CE_LineCentered(1, line);
		shown = 1;
		return;
	}
	if (CE_BatMsg_Line(line))                /* the battery protects itself: more exact than any text below */
	{
		CE_LineCentered(1, line);
		shown = 1;
		return;
	}
	if (s_pauseOn)                           /* Pause Battery Current: after the update, EPS and battery texts above */
	{
		CE_LineCentered(1, "PAUSED (Comm.Extras)");   /* 20 characters: the row is shared with the icons */
		shown = 1;
		return;
	}
	if (now == 'C' || now == 'T')            /* Cell Temp protections hold charging */
	{
		since = s_tempHitTick;               /* before OSTime: a frame arriving meanwhile cannot wrap the age */
		since = OSTime - since;
		left = since < TEMP_HOLD_TICKS ? (TEMP_HOLD_TICKS - since + 60UL * OS_TICKS_PER_SEC - 1) / (60UL * OS_TICKS_PER_SEC) : 0;
		p = CE_Str(line, now == 'C' ? "Resume: >" : "Resume: <");
		p = CE_Str(CE_Dec(p, now == 'C' ? s_tempMin + TEMP_RELEASE_C - 1 : s_tempMax - TEMP_RELEASE_C + 1, 0), "C");
		if (left)
			p = CE_Str(CE_Dec(CE_Str(p, ", "), (int32_t)left, 0), "m");
		*p = 0;
		CE_LineCentered(1, line);
		shown = 1;
		return;
	}
	if (now == 'R')                          /* Soft charge: the battery rests */
	{
		p = CE_Str(CE_Dec(CE_Str(line, "Recharge at SOC "), CE_Soft_ResumeSoc(), 0), "%");
		*p = 0;
		CE_LineCentered(1, line);
		shown = 1;
		return;
	}
	if (!low && !high && CE_Soft_HomeHint(line))   /* Soft charge holds the current down */
	{
		CE_LineCentered(1, line);
		shown = 1;
		return;
	}
	if (!low && !high)
	{
		if (s_reason)                        /* why it is in standby, see CE_Reason_Find */
		{
			CE_LineCentered(1, s_reasonLine);
			shown = 1;
			return;
		}
		if (CE_RunOnce_HomeText(line))       /* last: "Run Once: 0:41 left" while a run is on */
		{
			CE_LineCentered(1, line);
			shown = 1;
			return;
		}
		if (shown)
			CE_LineCentered(1, "");
		shown = 0;
		return;
	}
	since = OSTime - (low ? s_protDisTick : s_protChgTick);
	left = since < PROT_HOLD_TICKS ? (PROT_HOLD_TICKS - since + 60UL * OS_TICKS_PER_SEC - 1) / (60UL * OS_TICKS_PER_SEC) : 0;
	/* "Resume at 3.255V,12m" (20 characters): the block ends at that voltage, not only above it */
	p = CE_Dec(CE_Str(line, "Resume at "), low ? s_protMin + PROT_RELEASE_MV : s_protMax - PROT_RELEASE_MV, 3);
	*p++ = 'V';
	if (left)
	{
		p = CE_Str(p, ",");    /* the display font has no '&' */
		p = CE_Dec(p, (int32_t)left, 0);
		p = CE_Str(p, "m");
	}
	*p = 0;
	CE_LineCentered(1, line);
	shown = 1;
}

/* ---- the home screen while the battery is held ----
 *
 * Pause Battery Current and the cell protections hold the battery (chapters above). Three places
 * of the power-flow page say so, all from the same decision, CE_BlockNow:
 *   row 0, the state (CE_Home_StatusText, hook at the start of Sofar's Home_DrawStatus):
 *       "Charge (high cell)", "Disch. (low cell)", "Standby (paused)", "Charge (full)" ... for the block that applies
 *       to what the inverter does now; otherwise Sofar's own text, or with a reason (CE_Reason_Find)
 *       Sofar's state drawn here;
 *   row 1 (CE_Home_DrawProt, called from CE_Home_DrawCell): in this order "Keep SD card in: 37 s"
 *       (an update still open, CE_UpdMark_Left), "Run firmware update again" (no link to the DSPs),
 *       "Low cell: EPS stops" / "Low cell: no EPS", "Battery: over
 *       voltage" (a protection of the battery itself), "PAUSED (Comm.Extras)", the "Resume at 3.255V,12m" of that
 *       block or "Recharge at SOC 95%" of a rest, "Soft charge: 5 A" while Soft charge holds the
 *       charge current down, a reason, "Run Once: 0:41 left" while a Run Once run is on; Sofar's
 *       status line leaves the row alone meanwhile (CE_Row1InUse);
 *   next to the battery (CE_Home_DrawCell): the cell that block waits for (H / L); with no block
 *       named, the cell of an active block anyway (high first), else the one of the current
 *       direction.
 * A block of the direction the inverter does not go in is not mentioned in rows 0 and 1: it does
 * not stop what the inverter is doing, and it comes back as soon as the inverter goes that way.
 * The texts are English, like all texts of the Community Edition. */

/* The block that applies to what the inverter does now: 'L' the low cell (discharging blocked),
 * 'H' the high cell (charging blocked), 'P' Pause, 'R' the rest of Soft charge (charging held
 * after a full charge; it stands where the high cell stands), 0 none.
 *   Check charge, Charge          the high cell
 *   Check discharge, Discharge    the low cell
 *   Standby (no countdown)        Pause always; a cell block only for the direction Sofar's
 *                                 energy manager asks for (g_dspCmdMode: charge -> the high
 *                                 cell, discharge -> the low cell, auto -> the low cell first, then
 *                                 the high cell; standby -> none, the inverter waits for another
 *                                 reason, e.g. "Timing: outside windows", which CE_Reason_Find gives)
 *   EPS, fault, countdown, "Communicate Fail": none
 * The DSPs decide the state, not the work mode: in Passive, Auto and Timing they often stay in
 * Charge / Discharge at 0 A while a block holds.
 * line (may be 0): the state text for row 0, at most 19 characters, the width the original
 * clears ("Discharge (low cell)" would be 20, hence "Disch."). */
static char CE_BlockNow(char *line)
{
	char chg = s_pauseOn ? 'P' : CE_ChgBlockedByCell() ? 'H'
		: CE_ChgHeldByTemp() ? ((s_tempChg & CE_TEMP_COLD) ? 'C' : 'T') : CE_Soft_Resting() ? 'R' : 0;
	char dis = s_pauseOn ? 'P' : CE_DisBlockedByCell() ? 'L' : 0;
	const char *state;
	char now;
	char *p;

	if (!(SYS_FLAGS_NOW.b0.byte & SYSF_B0_DSP_READY))   /* "Communicate Fail" */
		return 0;
	switch (g_invStatus.state)
	{
	case INVSTATE_STANDBY:
		if (g_invStatus.wait != 0)                            /* the original's countdown */
			return 0;
		state = "Standby";
		if (s_pauseOn)
			now = 'P';
		else if (g_dspCmdMode == DSPCMD_CHARGE)
			now = chg;
		else if (g_dspCmdMode == DSPCMD_DISCHARGE)
			now = dis;
		else if (g_dspCmdMode == DSPCMD_AUTO)
			now = dis ? dis : chg;
		else
			now = 0;                                          /* standby asked for */
		break;
	case INVSTATE_CHECK_CHARGE:
	case INVSTATE_CHARGE:
		state = "Charge";
		now = chg;
		break;
	case INVSTATE_CHECK_DISCHARGE:
	case INVSTATE_DISCHARGE:
		state = "Disch.";
		now = dis;
		break;
	default:
		return 0;
	}
	if (now && line)
	{
		p = CE_Str(CE_Str(line, state), " (");
		p = CE_Str(CE_Str(p, now == 'P' ? "paused" : now == 'H' ? "high cell" : now == 'R' ? "full"
			: now == 'C' ? "cold" : now == 'T' ? "hot" : "low cell"), ")");
		p = CE_Pad(line, p, 19);             /* covers a longer text drawn before */
		*p = 0;
	}
	return now;
}

/* 1 = row 1 shows a text of the Community Edition (see CE_Home_DrawProt): called by Sofar's
 * Home_DrawStatus, which otherwise writes its "*" / " " into the middle of row 1 with every
 * refresh (made one character of our text flicker; measured in the emulator: pause during a
 * fault). Called after CE_Home_StatusText, so s_reason is up to date. */
int CE_Row1InUse(void)
{
	char now;

	if (s_pauseOn || s_reason || s_batMsgShow || s_epsCut || s_epsCutHold || CE_UpdMark_Left())
		return 1;
	now = CE_BlockNow(0);
	return now == 'L' || now == 'H' || now == 'R' || now == 'C' || now == 'T' || CE_Soft_HomeHint(0) || CE_RunOnce_HomeText(0);
}

static char s_stateText[20];             /* the blocked state text on the screen, "" = none (read by
											firmware/tools/releasetest.py) */

int CE_Home_StatusText(void)
{
	static uint8_t own;                      /* row 0 shows a state text drawn here: state + 1 */
	uint16_t state = g_invStatus.state;

	CE_Reason_Update(CE_AnyBlock());
	if (!CE_AnyBlock())
	{
		/* With a reason, draw the state here: the original would also clear one character of
		 * the row below with every refresh, and the reason would flicker. */
		s_stateText[0] = 0;
		if (!s_reason)
		{
			own = 0;
			return 0;
		}
		if (state > INVSTATE_DISCHARGE)                       /* a fault since the reason was found */
		{
			s_reason = own = 0;
			return 0;
		}
		if (own != state + 1)
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, "                   ", 0);
		own = (uint8_t)(state + 1);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_txtEps[state ? state + 2 : 1][g_language], 0);
		return 1;
	}
	own = 0;
	if (!CE_BlockNow(s_stateText))
	{
		s_stateText[0] = 0;
		return 0;
	}
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, s_stateText, 0);
	return 1;
}

/* -- the menu -- */

static uint8_t s_protEditMax;                /* the editor shows: 1 max, 0 min */
static uint16_t s_protEditVal;

static void CE_ProtMenu(void);

static void CE_Prot_Toggle(void)
{
	s_protOn = !s_protOn;
	if (!s_protOn)
	{
		s_protChgBlock = s_protDisBlock = 0;
		s_protChgCount = s_protDisCount = 0;     /* switched on again: a block needs its own readings */
	}
	CE_Prot_Save();
	CE_ProtMenu();
}

static void CE_ProtEdit_Draw(void)
{
	char line[PYL_COLS + 1];

	uint8_t b[8];
	char *p;

	CE_Line(3, line, CE_Str(CE_DecW(CE_Str(line, "        "), s_protEditVal, 3, 5), " V"));
	/* what the battery reports right now: the highest cell for the max limit, the lowest for
	 * the min limit (refreshed with every key) */
	p = CE_Str(line, "Battery now  ");
	if (CE_Cells_Get(b, 0))
		p = CE_Str(CE_DecW(p, s_protEditMax ? U16(b, 2) : U16(b, 0), 3, 5), " V");
	else
		p = CE_Str(p, "   --");
	CE_Line(8, line, p);
}

static void CE_ProtEdit_UpDown(void)
{
	uint16_t lo = s_protEditMax ? PROT_MAX_LO : PROT_MIN_LO;
	uint16_t hi = s_protEditMax ? PROT_MAX_HI : PROT_MIN_HI;

	if (g_key == KEY_UP && s_protEditVal + PROT_STEP <= hi)
		s_protEditVal += PROT_STEP;
	else if (g_key == KEY_DOWN && s_protEditVal >= lo + PROT_STEP)
		s_protEditVal -= PROT_STEP;
	CE_ProtEdit_Draw();
}

static void CE_ProtEdit_Save(void)
{
	/* A new limit starts from scratch: a block that the old limit caused is dropped together
	 * with its waiting time. If the cell is over the new limit, the next readings trip again. */
	if (s_protEditMax)
	{
		s_protMax = s_protEditVal;
		s_protChgBlock = s_protChgCount = 0;
	}
	else
	{
		s_protMin = s_protEditVal;
		s_protDisBlock = s_protDisCount = 0;
	}
	CE_Prot_Save();
	NAV_POP_SEL();
	CE_ProtMenu();
}

static void CE_ProtEdit_Back(void)
{
	NAV_POP_SEL();
	CE_ProtMenu();
}

static void CE_ProtEdit_Show(void);

/* The questions "OK: save": a key held down repeats (Key_Process: after half a second, then six times a second), and OK
 * held a little too long opened the question and answered it at once. CE_Ask_Shown when the question is on the
 * screen; its OK does nothing while CE_Ask_Held: until OK has been up for half a second. Also when OK
 * wakes the light (Task06): that press only shows the question. */
#define ASK_KEY_GAP (OS_TICKS_PER_SEC / 2)
static uint32_t s_askTick;

void CE_Ask_Shown(void)
{
	s_askTick = OSTime;
}

static int CE_Ask_Held(void)
{
	uint32_t t = OSTime - s_askTick;

	s_askTick = OSTime;
	return t < ASK_KEY_GAP;
}

static void CE_ProtEdit_AskOk(void)
{
	if (!CE_Ask_Held())
		CE_ProtEdit_Save();
}

/* OK in the editor: a value past Pylontech's alarm asks first (OK saves it, Back returns to the
 * editor with the value); any other value is saved at once */
static void CE_ProtEdit_Ok(void)
{
	static const char *const k_warnMax[7] = {
		"Above 3.590 V a cell takes", "almost no more charge, and", "the battery is close to",
		"its own cut-off (3.650 V).", "For a long battery life", "keep the default, 3.550 V.", "OK: save    Back: change",
	};
	static const char *const k_warnMin[7] = {
		"Below 3.110 V the battery", "is close to its low", "voltage limits and may",
		"switch itself off.", "For a long battery life", "keep the default, 3.155 V.", "OK: save    Back: change",
	};
	char line[PYL_COLS + 1];
	uint8_t i;

	if (s_protEditMax ? s_protEditVal <= PROT_WARN_MAX : s_protEditVal >= PROT_WARN_MIN)
	{
		CE_ProtEdit_Save();
		return;
	}
	g_menu[0].ok = CE_ProtEdit_AskOk;
	g_menu[0].back = CE_ProtEdit_Show;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	LCD_Clear();
	CE_RowNum(0, s_protEditMax ? "Max cell voltage" : "Min cell voltage", 1, s_protEditVal, 3, "V");
	for (i = 0; i < 7; i++)
		CE_Line(i + 2, line, CE_Str(line, (s_protEditMax ? k_warnMax : k_warnMin)[i]));
	CE_Ask_Shown();
}

static void CE_ProtEdit_Open(uint8_t isMax)
{
	NAV_PUSH_SEL();
	s_protEditMax = isMax;
	s_protEditVal = isMax ? s_protMax : s_protMin;
	CE_ProtEdit_Show();
}

/* the editor with s_protEditVal */
static void CE_ProtEdit_Show(void)
{
	uint8_t isMax = s_protEditMax;

	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CE_ProtEdit_Back;
	g_menu[0].ok = CE_ProtEdit_Ok;
	g_menu[0].down = g_menu[0].up = CE_ProtEdit_UpDown;
	LCD_Clear();
	LCD_DrawText(0, 0, isMax ? "Max cell voltage" : "Min cell voltage", 0);
	LCD_DrawText(0, 1, isMax ? "Charging stops above it" : "Discharging stops below it", 0);
	LCD_DrawText(0, 4, "Up, Down: 0.005 V", 0);
	LCD_DrawText(0, 5, "OK: save   Back: cancel", 0);
	{
		char line[PYL_COLS + 1];

		CE_Line(7, line, CE_Str(CE_DecW(CE_Str(line, "Default      "), isMax ? PROT_MAX_DEFAULT : PROT_MIN_DEFAULT, 3, 5), " V"));
	}
	CE_ProtEdit_Draw();
}

static void CE_ProtEdit_Max(void) { CE_ProtEdit_Open(1); }
static void CE_ProtEdit_Min(void) { CE_ProtEdit_Open(0); }

/* -- Soft charge: its own list under Pylontech Batteries (Soft Charge settings), and an editor for its two values -- */

static uint8_t s_softEditDrop;               /* the editor shows: 0 the target, 1 the SOC points */
static uint16_t s_softEditVal;

static void CE_SoftMenu(void);

static void CE_Soft_Toggle(void)
{
	CE_Soft_Switch(!s_softOn);
	CE_SoftMenu();
}

static void CE_SoftEdit_Draw(void)
{
	char line[PYL_COLS + 1];
	uint8_t b[8];
	char *p;

	if (s_softEditDrop)
	{
		CE_Line(3, line, CE_Str(CE_DecW(CE_Str(line, "        "), s_softEditVal, 0, 5), " %"));
		p = CE_Str(line, "SOC now      ");
		if (s_pylAny && OSTime - s_pylTick <= PYL_STALE && CE_Pyl_Get(PF_355, b))
			p = CE_Str(CE_DecW(p, U16(b, 0), 0, 5), " %");
		else
			p = CE_Str(p, "   --");
	}
	else
	{
		CE_Line(3, line, CE_Str(CE_DecW(CE_Str(line, "        "), s_softEditVal, 3, 5), " V"));
		/* the end of Balancing ("cell full"): 20 mV over this voltage */
		CE_Line(6, line, CE_Str(CE_DecW(CE_Str(line, "Charge ends  "), (uint16_t)(s_softEditVal + SOFT_OVER_MV), 3, 5), " V"));
		p = CE_Str(line, "Battery now  ");   /* the highest cell */
		if (CE_Cells_Get(b, 0))
			p = CE_Str(CE_DecW(p, U16(b, 2), 3, 5), " V");
		else
			p = CE_Str(p, "   --");
	}
	CE_Line(8, line, p);
}

static void CE_SoftEdit_UpDown(void)
{
	uint16_t lo = s_softEditDrop ? SOFT_DROP_LO : SOFT_TARGET_LO;
	uint16_t hi = s_softEditDrop ? SOFT_DROP_HI : SOFT_TARGET_HI;
	uint16_t step = s_softEditDrop ? 1 : PROT_STEP;

	if (g_key == KEY_UP && s_softEditVal + step <= hi)
		s_softEditVal += step;
	else if (g_key == KEY_DOWN && s_softEditVal >= lo + step)
		s_softEditVal -= step;
	CE_SoftEdit_Draw();
}

static void CE_SoftEdit_Back(void)
{
	NAV_POP_SEL();
	CE_SoftMenu();
}

static void CE_SoftEdit_Ok(void)
{
	if (s_softEditDrop)
		s_softDrop = (uint8_t)s_softEditVal;
	else
		s_softTarget = s_softEditVal;
	CE_Soft_Save();
	CE_SoftEdit_Back();
}

static void CE_SoftEdit_Open(uint8_t drop)
{
	char line[PYL_COLS + 1];

	NAV_PUSH_SEL();
	s_softEditDrop = drop;
	s_softEditVal = drop ? s_softDrop : s_softTarget;
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CE_SoftEdit_Back;
	g_menu[0].ok = CE_SoftEdit_Ok;
	g_menu[0].down = g_menu[0].up = CE_SoftEdit_UpDown;
	LCD_Clear();
	LCD_DrawText(0, 0, drop ? "Recharge after" : "Reduce current at", 0);
	LCD_DrawText(0, 1, drop ? "SOC drop that ends a rest" : "Highest cell: less current", 0);
	LCD_DrawText(0, 4, drop ? "Up, Down: 1 %" : "Up, Down: 0.005 V", 0);
	LCD_DrawText(0, 5, "OK: save   Back: cancel", 0);
	if (drop)
		CE_Line(7, line, CE_Str(CE_DecW(CE_Str(line, "Default      "), SOFT_DROP_DEFAULT, 0, 5), " %"));
	else
		CE_Line(7, line, CE_Str(CE_DecW(CE_Str(line, "Default      "), SOFT_TARGET_DEFAULT, 3, 5), " V"));
	CE_SoftEdit_Draw();
}

static void CE_SoftEdit_Target(void) { CE_SoftEdit_Open(0); }
static void CE_SoftEdit_Drop(void) { CE_SoftEdit_Open(1); }

/* Row `row` of the Cell Volt and Soft charge pages while they have no cell data: "Cell out of range: 1.200 V"
 * when the latest 0x373 is fresh but outside CE_CELLS_OK (the raw lowest cell if it is below PROT_PLAUSIBLE_LO,
 * else the raw highest): a real cell may be that low. Not for a lowest of 0 (zeros) or a lowest above
 * its highest (no reading at all). 26 columns: the value ends at the last one. 1 = written. The callers have
 * checked the battery type (PYLON). */
static uint8_t CE_CellOut_Line(uint8_t row, char *line)   /* line: the caller's PYL_COLS + 1 buffer */
{
	uint8_t b[8];
	uint32_t t = s_pyl373Tick;               /* before OSTime: a frame arriving meanwhile cannot wrap the age */
	uint16_t mn, mx;

	if (!t || OSTime - t > PYL_STALE || !CE_Pyl_Get(PF_373, b))
		return 0;
	mn = U16(b, 0);
	mx = U16(b, 2);
	if (!mn || mn > mx || CE_CELLS_OK(mn, mx))   /* a lowest of 0 (or zeros): no reading at all */
		return 0;
	CE_Line(row, line, CE_Str(CE_DecW(CE_Str(line, "Cell out of range:"), mn < PROT_PLAUSIBLE_LO ? mn : mx, 3, 6), " V"));
	return 1;
}

static void CE_SoftMenu(void)
{
	static const CeItem_t itemsOff[] = {
		{ "Enable", CE_Soft_Toggle },
		{ "Reduce current at", CE_SoftEdit_Target },
		{ "Recharge after", CE_SoftEdit_Drop },
	};
	static const CeItem_t itemsOn[] = {
		{ "Disable", CE_Soft_Toggle },
		{ "Reduce current at", CE_SoftEdit_Target },
		{ "Recharge after", CE_SoftEdit_Drop },
	};
	char line[PYL_COLS + 1];
	char *p;
	uint8_t ph = CE_Soft_Phase();
	uint32_t tick = s_protCellTick;          /* before OSTime: a frame arriving meanwhile cannot wrap the age */

	CE_List_Show(CE_SoftMenu, s_softOn ? itemsOn : itemsOff, 3, Menu_Back);
	CE_Line(4, line, CE_Str(line, s_softOn ? "Soft charge is ON" : "Soft charge is OFF"));
	p = CE_Str(CE_DecW(CE_Str(line, "Reduce "), s_softTarget, 3, 5), " V, rest -");
	CE_Line(5, line, CE_Str(CE_Dec(p, s_softDrop, 0), " %"));
	if (CE_Soft_Target() != s_softTarget)    /* held under the hard limit */
		CE_Line(6, line, CE_Str(CE_DecW(CE_Str(line, "In use "), CE_Soft_Target(), 3, 5), " V (Max cell)"));
	if (g_bms.type != BATTYPE_PYLON)
		CE_Line(7, line, CE_Str(line, "Battery type is not PYLON"));
	else if (!s_softOn)
		;
	else if (ph == CE_SOFTPHASE_REST)
	{
		CE_Line(7, line, CE_Str(CE_Str(line, "Now: ended, "), CE_Soft_ReasonText(s_softRest)));
		CE_Line(8, line, CE_Str(CE_Dec(CE_Str(line, "Recharge at SOC "), CE_Soft_ResumeSoc(), 0), " %"));
	}
	else if (!s_protCellSeen || OSTime - tick > PYL_STALE)
	{
		if (!CE_CellOut_Line(7, line))
			CE_Line(7, line, CE_Str(line, "No cell data: not active"));
	}
	else if (ph == CE_SOFTPHASE_BULK)
		CE_Line(7, line, CE_Str(line, "Now: full current"));
	else if (ph == CE_SOFTPHASE_TAPER)
		CE_Line(7, line, CE_Str(CE_Dec(CE_Str(line, "Now: reducing, "), k_softLevel[s_softLevel] / 100, 0), " A"));
	else
		CE_Line(7, line, CE_Str(CE_Dec(CE_Str(line, "Now: balancing, "), CE_Soft_TopMinutes(), 0), " min"));
}

static void CE_ProtMenu(void)
{
	static const CeItem_t itemsOff[] = {
		{ "Enable", CE_Prot_Toggle },
		{ "Max cell voltage", CE_ProtEdit_Max },
		{ "Min cell voltage", CE_ProtEdit_Min },
	};
	static const CeItem_t itemsOn[] = {
		{ "Disable", CE_Prot_Toggle },
		{ "Max cell voltage", CE_ProtEdit_Max },
		{ "Min cell voltage", CE_ProtEdit_Min },
	};
	char line[PYL_COLS + 1];
	char *p;
	uint32_t tick = s_protCellTick;          /* before OSTime: a frame arriving meanwhile cannot wrap the age */

	CE_List_Show(CE_ProtMenu, s_protOn ? itemsOn : itemsOff, 3, Menu_Back);
	CE_Line(4, line, CE_Str(line, s_protOn ? "Protections are ON" : "Protections are OFF"));
	p = CE_Str(CE_DecW(CE_Str(line, "Max "), s_protMax, 3, 5), " V  Min ");
	CE_Line(5, line, CE_Str(CE_DecW(p, s_protMin, 3, 5), " V"));
	if (g_bms.type != BATTYPE_PYLON)
		CE_Line(7, line, CE_Str(line, "Battery type is not PYLON"));
	else if (!s_protCellSeen || OSTime - tick > PYL_STALE)
	{
		if (!CE_CellOut_Line(7, line))
			CE_Line(7, line, CE_Str(line, "No cell data: not active"));
		if (s_protBadFrames)                 /* a battery that sends only readings that cannot be cells */
			CE_Line(8, line, CE_Dec(CE_Str(line, "Ignored bad readings: "), s_protBadFrames, 0));
	}
	else if (s_protChgBlock || s_protDisBlock)
	{
		p = CE_Str(line, "Blocked: ");
		p = CE_Str(p, s_protChgBlock ? "charge " : "");
		CE_Line(7, line, CE_Str(p, s_protDisBlock ? "discharge" : ""));
		/* the reading that started it */
		p = CE_Str(line, "Tripped at ");
		p = CE_Dec(p, s_protDisBlock ? s_protDisTripMv : s_protChgTripMv, 3);
		CE_Line(8, line, CE_Str(p, " V"));
	}
	else if (s_protBadFrames)
	{
		p = CE_Dec(CE_Str(line, "Ignored bad readings: "), s_protBadFrames, 0);
		CE_Line(8, line, p);
	}
}

/* -- Cell Temp protections: its list and its editor (whole degrees) -- */

static uint8_t s_tempEditMax;                /* the editor shows: 1 Max charge temp, 0 Min charge temp */
static uint8_t s_tempEditVal;
static void CE_TempMenu(void);

static void CE_Temp_Toggle(void)
{
	s_tempOn = !s_tempOn;
	s_tempChg = s_tempCount = 0;
	CE_Temp_Save();
	CE_TempMenu();
}

static void CE_TempEdit_Draw(void)
{
	char line[PYL_COLS + 1];
	char *p;
	uint32_t tick = s_tempTick;              /* before OSTime: a frame arriving meanwhile cannot wrap the age */

	CE_Line(3, line, CE_Str(CE_DecW(CE_Str(line, "        "), s_tempEditVal, 0, 5), " C"));
	p = CE_Str(line, "Battery now  ");      /* the lowest cell for the min, the highest for the max */
	if (s_tempSeen && OSTime - tick <= PYL_STALE)
		p = CE_Str(CE_DecW(p, s_tempEditMax ? s_tempHi : s_tempLo, 0, 5), " C");
	else
		p = CE_Str(p, "   --");
	CE_Line(8, line, p);
}

static void CE_TempEdit_UpDown(void)
{
	/* the other limit stays TEMP_GAP_C away */
	uint8_t lo = s_tempEditMax ? (s_tempMin + TEMP_GAP_C > TEMP_MAX_LO ? s_tempMin + TEMP_GAP_C : TEMP_MAX_LO) : TEMP_MIN_LO;
	uint8_t hi = s_tempEditMax ? TEMP_MAX_HI : (s_tempMax - TEMP_GAP_C < TEMP_MIN_HI ? s_tempMax - TEMP_GAP_C : TEMP_MIN_HI);

	if (g_key == KEY_UP && s_tempEditVal < hi)
		s_tempEditVal++;
	else if (g_key == KEY_DOWN && s_tempEditVal > lo)
		s_tempEditVal--;
	CE_TempEdit_Draw();
}

static void CE_TempEdit_Back(void)
{
	NAV_POP_SEL();
	CE_TempMenu();
}

/* a new limit starts from scratch: a hold the old limit caused ends at once */
static void CE_TempEdit_Ok(void)
{
	if (s_tempEditMax)
		s_tempMax = s_tempEditVal;
	else
		s_tempMin = s_tempEditVal;
	s_tempChg = s_tempCount = 0;
	CE_Temp_Save();
	CE_TempEdit_Back();
}

static void CE_TempEdit_Open(uint8_t isMax)
{
	char line[PYL_COLS + 1];

	NAV_PUSH_SEL();
	s_tempEditMax = isMax;
	s_tempEditVal = isMax ? s_tempMax : s_tempMin;
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CE_TempEdit_Back;
	g_menu[0].ok = CE_TempEdit_Ok;
	g_menu[0].down = g_menu[0].up = CE_TempEdit_UpDown;
	LCD_Clear();
	LCD_DrawText(0, 0, isMax ? "Max charge temp" : "Min charge temp", 0);
	LCD_DrawText(0, 1, isMax ? "No charging above it" : "No charging below it", 0);
	LCD_DrawText(0, 4, "Up, Down: 1 C", 0);
	LCD_DrawText(0, 5, "OK: save   Back: cancel", 0);
	CE_Line(7, line, CE_Str(CE_DecW(CE_Str(line, "Default      "), isMax ? TEMP_MAX_DEFAULT : TEMP_MIN_DEFAULT, 0, 5), " C"));
	CE_TempEdit_Draw();
}

static void CE_TempEdit_Max(void) { CE_TempEdit_Open(1); }
static void CE_TempEdit_Min(void) { CE_TempEdit_Open(0); }

static void CE_TempMenu(void)
{
	static const CeItem_t itemsOff[] = {
		{ "Enable", CE_Temp_Toggle },
		{ "Min charge temp", CE_TempEdit_Min },
		{ "Max charge temp", CE_TempEdit_Max },
	};
	static const CeItem_t itemsOn[] = {
		{ "Disable", CE_Temp_Toggle },
		{ "Min charge temp", CE_TempEdit_Min },
		{ "Max charge temp", CE_TempEdit_Max },
	};
	char line[PYL_COLS + 1];
	char *p;
	uint32_t tick = s_tempTick;              /* before OSTime, see CE_TempEdit_Draw */

	CE_List_Show(CE_TempMenu, s_tempOn ? itemsOn : itemsOff, 3, Menu_Back);
	CE_Line(4, line, CE_Str(line, s_tempOn ? "Protections are ON" : "Protections are OFF"));
	p = CE_Str(CE_Dec(CE_Str(line, "Min "), s_tempMin, 0), " C   Max ");   /* the settings, as Cell Volt */
	CE_Line(5, line, CE_Str(CE_Dec(p, s_tempMax, 0), " C"));
	if (g_bms.type != BATTYPE_PYLON)
		CE_Line(7, line, CE_Str(line, "Battery type is not PYLON"));
	else if (!s_tempSeen || OSTime - tick > PYL_STALE)
		CE_Line(7, line, CE_Str(line, "No cell data: not active"));
	else
	{
		if (CE_ChgHeldByTemp())
			CE_Line(7, line, CE_Str(line, (s_tempChg & CE_TEMP_COLD) ? "Charging held: cold" : "Charging held: hot"));
		p = CE_Str(CE_Dec(CE_Str(line, "Cells now "), s_tempLo, 0), " to ");
		CE_Line(8, line, CE_Str(CE_Dec(p, s_tempHi, 0), " C"));
	}
}

/* -- Low Battery Limits: one screen, the editor itself (the password screen has kept the way back) -- the Discharge Depth
 * on-grid and EPS (stored in the DSPs) and Force charge at SOC (a record in the EEPROM), PYLON only. They are edited together
 * because they belong together: both depths at most 95 - the setting (CE_Force_DepthFor), on-grid at most EPS. */

/* a line with a percentage, 0..100, at the right edge, without a space before the % */
static void CE_RowPct(uint8_t row, const char *label, uint16_t v)
{
	char line[PYL_COLS + 1];

	if (v > 100)
		v = 100;
	CE_Line(row, line, CE_Str(CE_Dec(CE_Pad(line, CE_Str(line, label), v < 10 ? PYL_COLS - 2 : v < 100 ? PYL_COLS - 3 : PYL_COLS - 4),
		v, 0), "%"));
}

enum { LOWBAT_ON = 0, LOWBAT_EPS, LOWBAT_FORCE, LOWBAT_LINES };   /* the lines */

static struct LowBat {
	uint8_t field;                           /* the picked line */
	uint8_t edit;                            /* 1: its number is being changed */
	uint8_t on, eps, force;                  /* as on the screen, % */
	uint8_t epsOwn;                          /* EPS has its own number: this one; 0 = it goes with on-grid */
	uint8_t forceOwn;                        /* Force charge at SOC at most this; 15 = as high as the depth allows */
	uint8_t stored;                          /* stored too deep for the setting, when the screen opened: how deep, at most 100; else 0 */
} s_lowBat, s_lowBatWas;                     /* ..Was: before the change, for Back */

/* a save of the depths failed: the DSPs can have the new ones in RAM and the old ones in their EEPROM, so the next save writes
 * even if the block it reads is as wanted, and Back asks them what they have */
static uint8_t s_lowBatRetry;

static uint16_t s_lowBatOn, s_lowBatEps;     /* g_bms's depths as this screen last read or saved them, to see a change from elsewhere (Modbus 0x13) */

/* PYLON, not the Trina variant (that one's rule has no SOC, EnergyMode_0) */
static int CE_LowBat_Applies(void)
{
	return g_bmsNow.type == BATTYPE_PYLON && g_oemTrina != 1;
}

/* the DSPs' battery block (parameter 0x3B, big-endian words: 9 = EPS depth, 10 = on-grid) into buf, the depths into g_bms:
 * they are stored there and only there, and the copy in g_bms can be old (never read at the start, a lost
 * acknowledgement). 0 = no answer, or another type's block */
#define BATBLOCK_CAPACITY 2
#define BATBLOCK_CHGV   6
#define BATBLOCK_OVERV  10
#define BATBLOCK_DEPTHS 18
#define BATBLOCK_SIZE   38
static int CE_LowBat_ReadBlock(uint8_t *buf)
{
	uint8_t i;

	if (DspParam_Read(DSPPARAM_BATTERY, buf) != 0)
		return 0;
	for (i = 0; i < BATTYPE_COUNT; i++)      /* an unknown code counts as PYLON (BatParams_FromDsp) */
		if (i != BATTYPE_PYLON && (buf[0] << 8 | buf[1]) == k_batTypes[i].code)
			return 0;                        /* another type's block: the type is being changed */
	g_bms.x24 = (uint16_t)(buf[0] << 8 | buf[1]);    /* read now, if it was not at the start (CE_PylMenu, CE_Force_KeepDepth) */
	g_bms.depthOffGrid = (uint16_t)(buf[BATBLOCK_DEPTHS] << 8 | buf[BATBLOCK_DEPTHS + 1]);
	g_bms.depthOnGrid = (uint16_t)(buf[BATBLOCK_DEPTHS + 2] << 8 | buf[BATBLOCK_DEPTHS + 3]);
	s_lowBatEps = g_bmsNow.depthOffGrid;
	s_lowBatOn = g_bmsNow.depthOnGrid;
	return 1;
}

/* what Over(V)Protection can be, in the menu and from a battery */
static int CE_LowBat_OverOk(uint16_t over)
{
	return over >= BMS_OVP_MIN && over <= BMS_OVP_MAX;
}

/* Words 1 (capacity) and 5 (over-voltage protection) of the block the DSPs give are live: 0xB2 / 6 (Task09) changes them in their
 * RAM. The battery's values may be stored, they are replaced again as soon as it is heard. But in DSPS's program the PCC frame
 * (0xB2 / 4) runs on into the same code and leaves its flags byte in word 1 and its trip counters, normally 0, in word 5 (seen in the
 * listing, not measured). So when word 5 is no possible value, or below Max Charge(V) and not in use, both words become the values in use, or
 * the defaults of a PYLON when g_bms has none (never read, or read after such a frame) */
static void CE_LowBat_NoGarbage(uint8_t *buf)
{
	const uint8_t *def = (const uint8_t *)k_batTypes[BATTYPE_PYLON].s;   /* word 1 first, little-endian */
	uint16_t chgV = (uint16_t)(buf[BATBLOCK_CHGV] << 8 | buf[BATBLOCK_CHGV + 1]);
	uint16_t over = (uint16_t)(buf[BATBLOCK_OVERV] << 8 | buf[BATBLOCK_OVERV + 1]);
	uint16_t use = g_bmsNow.overVProt, cap = g_bmsNow.capacity;

	if (CE_LowBat_OverOk(over) && (over >= chgV || over == use))   /* the battery's can be below the owner's Max Charge(V) */
		return;
	if (!CE_LowBat_OverOk(use))
	{
		cap = U16(def, 0);
		use = U16(def, 8);
		if (use <= chgV)
			use = (uint16_t)(chgV + BMS_OVP_MARGIN > BMS_OVP_MAX ? BMS_OVP_MAX : chgV + BMS_OVP_MARGIN);   /* as BmsCan_RxPylon */
	}
	buf[BATBLOCK_CAPACITY] = (uint8_t)(cap >> 8);
	buf[BATBLOCK_CAPACITY + 1] = (uint8_t)cap;
	buf[BATBLOCK_OVERV] = (uint8_t)(use >> 8);
	buf[BATBLOCK_OVERV + 1] = (uint8_t)use;
}

/* the depths on the screen to the DSPs; 0 = they did not confirm. Their own block goes back with the depths changed, nothing
 * else (but see CE_LowBat_NoGarbage): BatSet_SendToDsp would send the edit block of the Battery Parameter menu, set the current
 * limits, over a 0 A of the battery, and restart the CAN link */
static int CE_LowBat_SaveDepths(void)
{
	uint8_t buf[DSPPARAM_SIZE_LONG];
	uint8_t i, r = 1, same;
	uint16_t over;

	same = !s_lowBatRetry && s_lowBat.force <= s_fcSoc;   /* a higher setting needs depths that the DSPs confirmed: always write */
	s_lowBatRetry = 1;
	if (!CE_LowBat_ReadBlock(buf))
		return 0;
	if (same && g_bmsNow.depthOnGrid == s_lowBat.on && g_bmsNow.depthOffGrid == s_lowBat.eps)
		r = 0;                               /* stored already */
	buf[BATBLOCK_DEPTHS] = buf[BATBLOCK_DEPTHS + 2] = 0;
	buf[BATBLOCK_DEPTHS + 1] = s_lowBat.eps;
	buf[BATBLOCK_DEPTHS + 3] = s_lowBat.on;
	for (i = BATBLOCK_SIZE; i < DSPPARAM_SIZE_LONG; i++)
		buf[i] = 0;                          /* as BatSet_SendToDsp */
	if (!CE_LowBat_Applies())
		return 0;                            /* the type changed since the read */
	if (r != 0)
		CE_LowBat_NoGarbage(buf);
	for (i = 0; i < 3 && r != 0; i++)
		r = DspParam_Write(DSPPARAM_BATTERY, buf);
	if (r != 0)
		return 0;
	s_lowBatRetry = 0;
	over = (uint16_t)(buf[BATBLOCK_OVERV] << 8 | buf[BATBLOCK_OVERV + 1]);
	if (!CE_LowBat_OverOk(g_bmsNow.overVProt) && CE_LowBat_OverOk(over))
	{                                        /* none in use: these are now; else the RS485 poll sends its 0 with the next change of the capacity */
		g_bms.capacity = (uint16_t)(buf[BATBLOCK_CAPACITY] << 8 | buf[BATBLOCK_CAPACITY + 1]);
		g_bms.overVProt = over;
	}
	g_bms.depthOffGrid = s_lowBat.eps;
	g_bms.depthOnGrid = s_lowBat.on;
	s_lowBatEps = s_lowBat.eps;
	s_lowBatOn = s_lowBat.on;
	s_lowBat.stored = 0;
	s_lowBatWas.on = s_lowBat.on;            /* Back after a save that failed half way shows what is stored */
	s_lowBatWas.eps = s_lowBat.eps;
	return 1;
}

/* how many of the two copies of the setting's record say r; one without a record says the default */
static int CE_LowBat_ForceStored(const uint8_t *r)
{
	uint8_t b[8];
	uint8_t i, k;
	int good = 0;

	for (k = 0; k < 2; k++)
	{
		if (Eeprom_Read(b, CE_FCSOC_ADDR + k * EE_MIRROR, 8) != 0)
			continue;
		for (i = 0; i < 8 && b[i] == r[i]; i++)
			;
		if (i == 8 || (r[2] == FORCE_SOC_ORIG && (b[0] != r[0] || b[1] != r[1])))
			good++;
	}
	return good;
}

/* the setting on the screen to the EEPROM; acts with the next pass of the energy manager, up to a minute later. Saved means
 * both copies (2): with only one, damage to it later would bring back the other's old value. 1 = in one copy, and in use; 0 = not
 * saved: the setting in use is what the EEPROM gives back, or stays if neither copy can be read */
static int CE_LowBat_SaveForce(void)
{
	uint8_t r[8] = { 'C', 'E', 0, CE_FCSOC_TAG, 0, 0, 0, 0 };
	int copies;

	r[2] = s_lowBat.force;
	r[7] = (uint8_t)(CE_FCSOC_TAG + s_lowBat.force);
	copies = s_fcSoc == s_lowBat.force ? CE_LowBat_ForceStored(r) : 0;
	if (copies < 2)
	{
		CE_Rec_Save(r, CE_FCSOC_ADDR, 8);
		CE_Force_Load();
		copies = s_fcSoc == s_lowBat.force ? CE_LowBat_ForceStored(r) : 0;
	}
	s_lowBatWas.force = s_fcSoc;             /* as above */
	return copies;
}

/* a number at the right edge of its row: the whole row inverted when it is the picked line, only the number while it is changed */
static void CE_LowBat_Number(uint8_t row, const char *label, uint8_t v, uint8_t field)
{
	char line[PYL_COLS + 1];
	int picked = s_lowBat.field == field;

	*CE_Str(CE_Dec(CE_Pad(line, CE_Str(line, label), v < 10 ? PYL_COLS - 2 : PYL_COLS - 3), v, 0), "%") = 0;
	LCD_DrawText(0, row, line, picked && !s_lowBat.edit);
	if (picked && s_lowBat.edit)
		LCD_DrawText(PYL_COLS - 3, row, line + PYL_COLS - 3, 1);
}

static void CE_LowBat_Draw(void)
{
	char line[PYL_COLS + 1];
	char *p;
	const char *t = "";
	uint8_t normal = CE_Force_DepthFor(FORCE_SOC_ORIG);

	CE_LowBat_Number(1, "Discharge Depth", s_lowBat.on, LOWBAT_ON);
	CE_LowBat_Number(2, "EPS (power cut) depth", s_lowBat.eps, LOWBAT_EPS);
	CE_LowBat_Number(3, "Force charge at SOC", s_lowBat.force, LOWBAT_FORCE);
	if (s_lowBat.field == LOWBAT_ON)         /* what the picked line means */
		p = CE_Dec(CE_Str(line, "Stops at SOC "), 100 - s_lowBat.on, 0);
	else if (s_lowBat.field == LOWBAT_EPS)
		p = CE_Dec(CE_Str(line, "Power cut: stops at "), 100 - s_lowBat.eps, 0);
	else
		p = CE_Dec(CE_Str(CE_Dec(CE_Str(line, "From grid, "), s_lowBat.force, 0), "% up to "), s_lowBat.force + FORCE_SOC_SPAN, 0);
	p = CE_Str(p, "%");
	if (s_lowBat.field == LOWBAT_ON && s_lowBat.on != s_lowBat.eps && g_storageMode == WORKMODE_PEAK_SHAVING)
		p = CE_Str(line, "Peak Shaving: EPS counts");    /* EnergyMode_4 */
	CE_Line(5, line, p);
	CE_Line(6, line, CE_Str(CE_Dec(CE_Str(line, "Default: "), s_lowBat.field == LOWBAT_FORCE ? FORCE_SOC_ORIG : normal, 0), "%"));
	if (s_lowBat.edit && s_lowBat.field == LOWBAT_FORCE && s_lowBat.force < FORCE_SOC_ORIG
		&& s_lowBat.force + s_lowBat.eps >= 100 - FORCE_DEPTH_GAP)
		t = "Higher: lower the depths";      /* why Up does nothing */
	else if (s_lowBat.edit && s_lowBat.field == LOWBAT_EPS && s_lowBat.eps == s_lowBat.on)
		t = "Not below Discharge Depth";     /* why Down does nothing */
	else if (s_lowBat.eps > 85)
		t = "DEEP: wear, may switch off";
	else if (s_lowBat.eps > normal)
		t = "Deeper: more battery wear.";
	if (s_lowBat.stored > s_lowBat.eps)      /* set remotely, or by another firmware; until it is saved */
		CE_Line(7, line, CE_Str(CE_Dec(CE_Str(line, "Stored "), s_lowBat.stored, 0), "%: save to lower"));
	else
		CE_Line(7, line, CE_Str(line, t));
	CE_Line(8, line, CE_Str(line, s_lowBat.edit ? "OK: save      Back: cancel" : "OK: change      Back: exit"));
}

/* the other numbers after a change of a depth: EPS never below on-grid, Force charge at SOC as high as the deeper one allows */
static void CE_LowBat_Follow(void)
{
	uint8_t max;

	s_lowBat.eps = s_lowBat.epsOwn > s_lowBat.on ? s_lowBat.epsOwn : s_lowBat.on;
	max = (uint8_t)(100 - FORCE_DEPTH_GAP - s_lowBat.eps);
	s_lowBat.force = max < s_lowBat.forceOwn ? max : s_lowBat.forceOwn;
}

static void CE_LowBat_UpDown(void)
{
	int8_t d = g_key == KEY_UP ? 1 : g_key == KEY_DOWN ? -1 : 0;
	uint8_t deepest = CE_Force_DepthFor(FORCE_SOC_LO);
	uint8_t v, hi;

	if (!s_lowBat.edit)                      /* pick a line; round at the ends, as in the lists */
	{
		s_lowBat.field = (uint8_t)((s_lowBat.field + LOWBAT_LINES - d) % LOWBAT_LINES);
		CE_LowBat_Draw();
		return;
	}
	switch (s_lowBat.field) {
	case LOWBAT_ON:
		v = (uint8_t)(s_lowBat.on + d);
		if (v <= deepest)                    /* 0 - 1 = 255 */
			s_lowBat.on = v;
		CE_LowBat_Follow();
		break;
	case LOWBAT_EPS:
		v = (uint8_t)(s_lowBat.eps + d);
		if (v >= s_lowBat.on && v <= deepest)
			s_lowBat.epsOwn = v > s_lowBat.on ? v : 0;
		CE_LowBat_Follow();
		break;
	default:
		hi = (uint8_t)(100 - FORCE_DEPTH_GAP - s_lowBat.eps);
		if (hi > FORCE_SOC_ORIG)
			hi = FORCE_SOC_ORIG;
		v = (uint8_t)(s_lowBat.force + d);
		if (v >= FORCE_SOC_LO && v <= hi)
			s_lowBat.force = v;
		s_lowBat.forceOwn = s_lowBat.force < hi ? s_lowBat.force : FORCE_SOC_ORIG;
		break;
	}
	CE_LowBat_Draw();
}

static void CE_LowBat_Ok(void);
static void CE_LowBat_Back(void);

/* the screen with the numbers as they are now */
static void CE_LowBat_Show(void)
{
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CE_LowBat_Back;
	g_menu[0].ok = CE_LowBat_Ok;
	g_menu[0].down = g_menu[0].up = CE_LowBat_UpDown;
	LCD_Clear();
	LCD_DrawText(0, 0, "Low Battery Limits", 0);
	CE_LowBat_Draw();
	CE_Ask_Shown();                          /* OK still held down from the screen before does nothing here */
}

static void CE_LowBat_MessageOk(void)
{
	if (CE_Ask_Held())
		return;
	if (g_menu[0].back == Menu_Back)         /* called by name, so that stackcheck can follow it */
		Menu_Back();
	else
		CE_LowBat_Show();
}

/* four rows of text; OK, once it was released, and Back both lead to next: CE_LowBat_Show or Menu_Back */
static void CE_LowBat_Message(const char *l2, const char *l3, const char *l4, const char *l5, Fn_t next)
{
	LCD_Clear();
	LCD_DrawText(0, 2, l2, 0);
	LCD_DrawText(0, 3, l3, 0);
	LCD_DrawText(0, 4, l4, 0);
	LCD_DrawText(0, 5, l5, 0);
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = next;
	g_menu[0].ok = CE_LowBat_MessageOk;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	CE_Ask_Shown();
}

/* EPS and the setting go with the depth from here on, unless they are not what goes with it: the screen as it opens */
static void CE_LowBat_Own(void)
{
	uint8_t max = (uint8_t)(100 - FORCE_DEPTH_GAP - s_lowBat.eps);

	s_lowBat.epsOwn = s_lowBat.eps > s_lowBat.on ? s_lowBat.eps : 0;
	s_lowBat.forceOwn = s_lowBat.force < max ? s_lowBat.force : FORCE_SOC_ORIG;
}

/* the setting is in one copy only (1; it is in use then) or not saved (0); l2: what became of the depths */
static void CE_LowBat_ForceFailed(int copies, const char *l2)
{
	if (copies == 1)
		CE_LowBat_Message(l2, "Force charge: one of its", "two copies NOT saved.", "Please try again.", CE_LowBat_Show);
	else if (*l2)
		CE_LowBat_Message(l2, "Force charge NOT saved:", "memory did not take it.", "Please try again.", CE_LowBat_Show);
	else
		CE_LowBat_Message("", "Not saved: the memory", "did not take the value.", "Please try again.", CE_LowBat_Show);
}

/* Two places keep the numbers, and either write can fail. The order holds the rule "both depths at most 95 - the setting" at
 * every moment: a lower setting (or the same) is stored before the depths, a higher one after them. A failure half way leaves a pair that
 * fits; the message says what was saved, OK leads back to the change, and saving again does the rest. An unchanged setting
 * whose copies cannot be repaired holds up only deeper depths; the message comes all the same. */
static void CE_LowBat_Save(void)
{
	char line[PYL_COLS + 1];
	int lower = s_lowBat.force < s_fcSoc, higher = s_lowBat.force > s_fcSoc;
	int deeper = s_lowBat.on > s_lowBatWas.on || s_lowBat.eps > s_lowBatWas.eps;
	int depths = s_lowBat.on != s_lowBatWas.on || s_lowBat.eps != s_lowBatWas.eps || s_lowBat.stored != 0;
	int copies = 2;

	LCD_DrawText(0, 8, "Wait...                   ", 0);
	if (!CE_LowBat_Applies())
	{
		CE_LowBat_Message("Not saved: the battery", "type has changed.", "", "", Menu_Back);
		return;
	}
	if (!higher)
		copies = CE_LowBat_SaveForce();
	if (copies < 2 && (lower || deeper || s_fcSoc != s_lowBat.force))    /* (the other copy's value can be in use now) */
		CE_LowBat_ForceFailed(copies, depths && copies ? "Discharge Depth NOT saved." : "");
	else if (!CE_LowBat_SaveDepths())
	{
		if (lower)
			*CE_Str(CE_Dec(CE_Str(line, "Force charge saved: "), s_lowBat.force, 0), "%") = 0;
		if (!higher && !depths)
			CE_LowBat_Message(lower ? line : "", "Depths not confirmed by", "the power boards.", "Please try again.", CE_LowBat_Show);
		else
			CE_LowBat_Message(lower ? line : "", lower ? "Depth NOT saved: the power" : "Not saved: the power",
				"boards did not confirm.", "Please try again.", CE_LowBat_Show);
	}
	else if ((higher ? copies = CE_LowBat_SaveForce() : copies) < 2)
		CE_LowBat_ForceFailed(copies, depths ? "Discharge Depth saved." : "");
	else
	{
		s_lowBat.edit = 0;                   /* saved: pick a line again */
		CE_LowBat_Own();
		CE_LowBat_Show();
	}
}

static void CE_LowBat_Load(void);

/* the depths were changed elsewhere since this screen read them (a failed save reads them too) */
static int CE_LowBat_Changed(void)
{
	return g_bmsNow.depthOnGrid != s_lowBatOn || g_bmsNow.depthOffGrid != s_lowBatEps;
}

static void CE_LowBat_AskOk(void)
{
	if (CE_Ask_Held())
		return;
	if (CE_LowBat_Changed())
		CE_LowBat_Load();                    /* as in CE_LowBat_Ok */
	else
		CE_LowBat_Save();
}

static void CE_LowBat_Ok(void)
{
	char line[PYL_COLS + 1];
	uint8_t normal = CE_Force_DepthFor(FORCE_SOC_ORIG);

	if (CE_Ask_Held())                       /* OK held down starts the change, but does not save; nor the other way round */
		return;
	if (CE_LowBat_Changed())
	{
		CE_LowBat_Load();                    /* show those first; nothing is saved over them unseen */
		return;
	}
	if (!s_lowBat.edit)
	{
		s_lowBatWas = s_lowBat;
		s_lowBat.edit = 1;
		CE_LowBat_Draw();
		return;
	}
	/* a depth above Sofar's maximum, and deeper than before: ask (the battery does not send the depth it is rated for) */
	if ((s_lowBat.on <= normal || s_lowBat.on <= s_lowBatWas.on) && (s_lowBat.eps <= normal || s_lowBat.eps <= s_lowBatWas.eps))
	{
		CE_LowBat_Save();
		return;
	}
	g_menu[0].ok = CE_LowBat_AskOk;
	g_menu[0].back = CE_LowBat_Show;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	LCD_Clear();
	LCD_DrawText(0, 0, "Go deeper than normal?", 0);
	if (s_lowBat.on == s_lowBat.eps)
	{
		CE_RowPct(1, "Discharge Depth", s_lowBat.on);
		CE_RowPct(2, "Force charge at SOC", s_lowBat.force);
		CE_Line(3, line, CE_Str(CE_Dec(CE_Str(line, "Only "), 100 - s_lowBat.on, 0), "% stays in the"));
		LCD_DrawText(0, 4, "battery: more wear, may", 0);
		LCD_DrawText(0, 5, "switch off, and nothing is", 0);
		LCD_DrawText(0, 6, "left for a power cut.", 0);
	}
	else
	{
		CE_RowPct(1, "Discharge Depth", s_lowBat.on);
		CE_RowPct(2, "EPS (power cut) depth", s_lowBat.eps);
		CE_RowPct(3, "Force charge at SOC", s_lowBat.force);
		CE_Line(4, line, CE_Str(CE_Dec(CE_Str(line, g_storageMode == WORKMODE_PEAK_SHAVING ? "Only " : "In a power cut only "), 100 - s_lowBat.eps, 0), "%"));
		LCD_DrawText(0, 5, "stays in the battery: more", 0);
		LCD_DrawText(0, 6, "wear, may switch off.", 0);
	}
	CE_Line(7, line, CE_Str(CE_Dec(CE_Str(line, "Rated for "), s_lowBat.eps, 0), "%? See manual."));
	LCD_DrawText(0, 8, "OK: save      Back: change", 0);
	CE_Ask_Shown();
}

static void CE_LowBat_Back(void)
{
	if (!s_lowBat.edit)
	{
		Menu_Back();
		return;
	}
	/* a save failed: the DSPs know what they have, or do not answer; stored: what fits can have changed with the setting */
	if (s_lowBatRetry || s_lowBat.stored || CE_LowBat_Changed())
	{
		LCD_DrawText(0, 8, "Wait...                   ", 0);
		CE_LowBat_Load();
		return;
	}
	s_lowBat.on = s_lowBatWas.on;            /* not saved: the numbers as before the change */
	s_lowBat.eps = s_lowBatWas.eps;
	s_lowBat.force = s_lowBatWas.force;
	s_lowBat.edit = 0;
	CE_LowBat_Own();
	CE_LowBat_Draw();
}

/* the stored numbers to the screen, the picked line stays */
static void CE_LowBat_Load(void)
{
	uint8_t buf[DSPPARAM_SIZE_LONG];
	uint16_t on, eps;
	uint8_t max = CE_Force_DepthFor(s_fcSoc);

	if (!CE_LowBat_Applies())
	{
		CE_LowBat_Message("", g_bmsNow.type != BATTYPE_PYLON ? "Battery type is not PYLON" : "Not used by this inverter", "", "", Menu_Back);
		return;
	}
	if (!CE_LowBat_ReadBlock(buf))
	{
		CE_LowBat_Message("The power boards do not", "answer.", "Please try again later.", "", Menu_Back);
		return;
	}
	/* EPS at most what goes with the setting, on-grid at most EPS (the DSPs stop there) */
	on = s_lowBatOn;
	eps = s_lowBatEps;
	s_lowBat.stored = on <= max && eps <= max ? 0 : on > 100 || eps > 100 ? 100 : (uint8_t)(on > eps ? on : eps);
	if (eps > max)
		eps = max;
	if (on > eps)
		on = eps;
	s_lowBat.edit = 0;
	s_lowBat.on = (uint8_t)on;
	s_lowBat.eps = (uint8_t)eps;
	s_lowBat.force = s_fcSoc;
	CE_LowBat_Own();
	CE_LowBat_Show();
}

static void CE_LowBat_AfterPassword(void)
{
	g_curScreen = CE_LowBat_AfterPassword;
	s_pwdAsking = 0;
	LCD_Clear();
	LCD_DrawText(0, 0, "Low Battery Limits", 0);
	LCD_DrawText(0, 8, "Wait...", 0);
	s_lowBat.field = LOWBAT_ON;
	CE_LowBat_Load();
}

/* Hook in Menu_BatDischargeDepth for a PYLON battery, rows 5..8. Sofar's editor shows a stored depth above its maximum
 * as the maximum (NumEdit_Step), as if there were nothing to lower: say what is stored. Else where to get more. */
void CE_Force_DrawDepthHint(int max)
{
	char line[PYL_COLS + 1];
	uint16_t on = g_bmsNow.depthOnGrid, off = g_bmsNow.depthOffGrid;

	if (g_bmsNow.type == BATTYPE_PYLON && (on > max || off > max))   /* another type stored: its depths do not count here */
	{
		CE_Line(5, line, CE_Str(CE_Dec(CE_Str(CE_Dec(CE_Str(line, "Stored: "), on, 0), "%, EPS "), off, 0), "%"));
		LCD_DrawText(0, 6, "Lower: OK, then Save", 0);
		if (g_oemTrina != 1 && on <= CE_Force_DepthFor(FORCE_SOC_LO) && off <= CE_Force_DepthFor(FORCE_SOC_LO))
		{
			LCD_DrawText(0, 7, "To keep it: Community", 0);
			LCD_DrawText(0, 8, "Extras, Low Battery Limits", 0);
		}
	}
	else if (g_oemTrina != 1 && max < CE_Force_DepthFor(FORCE_SOC_LO))
	{
		CE_Line(5, line, CE_Str(CE_Dec(CE_Str(line, "Max "), max, 0), "%. To go deeper, use"));
		LCD_DrawText(0, 6, "Low Battery Limits in", 0);
		LCD_DrawText(0, 7, "Community Extras,", 0);
		LCD_DrawText(0, 8, "Pylontech Batteries", 0);
	}
}

/* Hook in Menu_BatteryParam_Ok, after the defaults of the picked type were taken (PYLON: 80 / 80 %, lead acid 50 / 50).
 * The way to every battery parameter leads through that list, so the stored depth was lost with the next Save of anything.
 * The type picked is the stored one: the stored depths stay, each at most what the menu allows now and on-grid at most EPS
 * (the DSPs stop at the EPS depth anyway). Not when the DSPs' battery block was never read or is not of this type (x24, its
 * type code; 0 is also AMASS's): then the defaults repair it, as in Sofar's firmware. Returns DEPTHKEEP_*. */
int CE_Force_KeepDepth(void)
{
	uint16_t on = g_bmsNow.depthOnGrid, off = g_bmsNow.depthOffGrid;
	uint16_t type = g_batteryTypeSetting.type;
	uint8_t max = CE_Depth_Limit(type);
	int r = DEPTHKEEP_KEPT;

	if (type != g_bmsNow.type || type >= BATTYPE_COUNT || g_bmsNow.x24 != k_batTypes[type].code || on > 100 || off > 100
		|| (g_bmsNow.x24 == 0 && on == 0 && off == 0))
		return DEPTHKEEP_DEFAULT;
	if (off > max) {
		off = max;
		r = DEPTHKEEP_LOWERED;
	}
	if (on > off) {
		on = off;
		r = DEPTHKEEP_LOWERED;
	}
	g_batteryTypeSetting.depthOnGrid = on;
	g_batteryTypeSetting.depthOffGrid = off;
	return r;
}

/* The edit block and "a type was picked" (it decides where Back of the type list leads) as they were before the pick */
static Bms_t s_batPickOld;
static uint8_t s_batPickOldF1;

/* Menu_BatteryParam_Ok, before it changes anything */
void CE_BatType_Keep(void)
{
	MemCopy(&s_batPickOld, &g_batteryTypeSetting, sizeof(s_batPickOld));
	s_batPickOldF1 = g_stateFlags.b2.f1;
}

/* Back on the message: the pick never happened. The type list again, on the line that was picked. */
void CE_BatType_Undo(void)
{
	uint8_t line = g_menuSel, depth = g_navSel.depth;

	MemCopy(&g_batteryTypeSetting, &s_batPickOld, sizeof(s_batPickOld));
	SF_SET(b2, f1, s_batPickOldF1);
	Menu_BatteryParam();
	g_navSel.depth = depth;                  /* it pushed its line again; the first one is still there */
	if (line != g_menuSel && line <= g_menuLast) {
		Menu_DrawLine(g_menuSel + 1, g_menuSel, g_menu[g_menuSel].text, 0);
		g_menuSel = line;
		Menu_DrawLine(line + 1, line, g_menu[line].text, 1);
	}
}

/* Menu_BatteryParam_Ok, instead of Sofar's "Success", which sounds as if something was stored: only Save stores. The name is the
 * line that was picked; OK leads to the parameter list, Back to the type list (CE_BatType_Undo). */
void CE_BatType_Message(int kept)
{
	uint8_t col;

	LCD_Clear();
	col = LCD_DrawText(0, 0, g_menu[g_menuSel].text, 0);
	LCD_DrawText(col, 0, " selected", 0);
	LCD_DrawText(0, 2, "Default values are loaded.", 0);
	if (kept == DEPTHKEEP_KEPT)
		LCD_DrawText(0, 3, "Discharge Depth is kept.", 0);
	else if (kept == DEPTHKEEP_LOWERED)
		LCD_DrawText(0, 3, "Discharge Depth lowered.", 0);
	LCD_DrawText(0, 5, "Nothing is saved until you", 0);
	LCD_DrawText(0, 6, "choose Save in the list.", 0);
	LCD_DrawText(0, 8, "OK: continue  Back: cancel", 0);
}

static void CE_Force_DepthAskOk(void)
{
	if (!CE_Ask_Held())
		BatDepth_Take();
}

/* Hook in BatPctPair_Apply (OK on the second number of Discharge Depth): a PYLON battery with a depth above Sofar's
 * maximum asks first (the battery does not send the depth it is rated for). The EPS number is never the smaller one. OK
 * takes both numbers, Back returns to the list without them. 1 = the question is on the screen. "Save" does not ask. */
int CE_Force_DepthAsk(int depth)
{
	char line[PYL_COLS + 1];

	if (g_batteryTypeSetting.type != BATTYPE_PYLON || g_oemTrina == 1 || depth <= CE_Force_DepthFor(FORCE_SOC_ORIG))
		return 0;
	g_menuSel = g_menuLast = 0;
	g_menu[0].ok = CE_Force_DepthAskOk;
	g_menu[0].back = BatDischargeDepth_Back;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	LCD_Clear();
	LCD_DrawText(0, 0, "Check the battery's DOD", 0);
	CE_RowPct(1, g_numEdit.min < depth ? "EPS Discharge Depth" : "Discharge Depth", (uint16_t)depth);   /* min: on-grid */
	LCD_DrawText(0, 2, "Normal maximum is 80%.", 0);
	CE_Line(3, line, CE_Str(CE_Dec(CE_Str(CE_Dec(CE_Str(line, "At "), depth, 0), "% only "), 100 - depth, 0), "% stays in"));
	LCD_DrawText(0, 4, "the battery. It wears", 0);
	LCD_DrawText(0, 5, "faster and may switch off.", 0);
	CE_Line(6, line, CE_Str(CE_Dec(CE_Str(line, "Is it rated for "), depth, 0), "%? See"));
	LCD_DrawText(0, 7, "its data sheet.", 0);
	LCD_DrawText(0, 8, "OK: accept Back: cancel", 0);
	CE_Ask_Shown();
	return 1;
}

/* row 1 of Sofar's number screens: label and value (0.1 units), written like the number below it, no blank before the unit */
static void CE_Bat_DrawValue(const char *label, uint16_t v, const char *unit)
{
	char val[16];

	*CE_Str(CE_Dec(val, v, 1), unit) = 0;
	CE_Row(1, label, val, "");
}

/* Max Charge(V), Over(V)Protection and, for Dowell, Min Discharge(V): these batteries send the charge voltage with every 0x351
 * frame, and it replaces the setting (bmscan.c, bmscan_type5.c). Of the other types only DEFAULT has these lines in the menu, and
 * there the setting counts. The value is the battery's only while the frames come: a silent battery, or a Pylontech on the RS485
 * cable (Pylon_GetChargeMgmt takes the currents only), leaves the setting in use. */
void CE_Bat_DrawOverride(uint16_t volt)
{
	uint16_t type = g_batteryTypeSetting.type;
	uint16_t chg, disch;
	uint32_t seen = s_pyl351Tick;                /* before OSTime: a frame arriving meanwhile cannot wrap the age */
	const char *end = "until the battery reports.";

	if (type != BATTYPE_PYLON && type != BATTYPE_DOWELL)
		return;
	if (type != g_bmsNow.type)               /* picked, not saved: g_bms still has the other battery */
		LCD_DrawText(0, 1, "The battery sets this.", 0);
	else if (type == BATTYPE_PYLON ? CE_Reason_Limits(&chg, &disch) : s_pylLen[PF_351] != 0 && OSTime - seen <= PYL_STALE)
		CE_Bat_DrawValue("Battery sets this:", volt, "V");
	else
		end = "until the battery sends it";
	LCD_DrawText(0, 4, "Your value is used only", 0);
	LCD_DrawText(0, 5, end, 0);
}

/* Max Charge(A), Max Discharge(A): the setting is an upper limit of what the battery allows (Bms_SetCurrentLimits), for every type
 * with a BMS. The number, as the battery sent it, only for PYLON and while it is heard. */
void CE_Bat_DrawLower(int dis)
{
	uint16_t chg, disch;

	if (g_batteryTypeSetting.type >= BATTYPE_DEFAULT)
		return;                              /* no BMS: the setting is all there is */
	if (g_batteryTypeSetting.type == BATTYPE_PYLON && CE_Reason_Limits(&chg, &disch)) {
		CE_Bat_DrawValue("Battery allows:", dis ? disch : chg, "A");
		LCD_DrawText(0, 4, "The lower value is used.", 0);
	} else {
		LCD_DrawText(0, 4, "The battery can lower it.", 0);
	}
}

/* Hook in Menu_BatOverVProt (the vendor's "Over(V)Protection" setting of the battery, a limit
 * on the stack voltage): for type PYLON say that per-cell limits exist and where they are */
void CE_Prot_DrawHint(void)
{
	if (g_batteryTypeSetting.type != BATTYPE_PYLON)   /* the type picked, whose parameters are on the screen */
		return;
	LCD_DrawText(0, 7, s_protOn ? "Cell Volt Protection    ON" : "Cell Volt Protection   OFF", 0);
	LCD_DrawText(0, 8, "See Community Extras", 0);
}

static void CE_ProtMenu_AfterPassword(void)
{
	g_menuSel = 0;
	CE_ProtMenu();
}

static void CE_TempMenu_AfterPassword(void)
{
	g_menuSel = 0;
	CE_TempMenu();
}

static void CE_SoftMenu_AfterPassword(void)
{
	g_menuSel = 0;
	CE_SoftMenu();
}

/* the password first, like the battery settings; Back from the list that follows returns here */
static void CE_PylMenu_Password(Fn_t after)
{
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = g_menuLast = 0;
	Msg_InputPassword();
	g_pwdCancelScreen = Menu_Back;
	g_pwdOkScreen = after;
	Menu_Password();
}

static void CE_ProtMenu_Open(void) { CE_PylMenu_Password(CE_ProtMenu_AfterPassword); }
static void CE_SoftMenu_Open(void) { CE_PylMenu_Password(CE_SoftMenu_AfterPassword); }
static void CE_TempMenu_Open(void) { CE_PylMenu_Password(CE_TempMenu_AfterPassword); }
static void CE_LowBat_Open(void) { CE_PylMenu_Password(CE_LowBat_AfterPassword); }

/* -- Community Extras -> Pylontech Batteries: the pages, and the settings behind the password -- */

static void CE_PylMenu_Back(void)
{
	NAV_POP_SEL();
	CE_Extras();
}

/* a line of the list: the name, and its state at the right edge (24 characters after "n.") */
#define PYL_ITEM_COLS (PYL_COLS - 2)

static const char *CE_PylMenu_Item(char *buf, const char *name, const char *state)
{
	char *p = CE_Str(buf, name);
	uint8_t n = 0;

	while (state[n])
		n++;
	*CE_Str(CE_Pad(buf, p, (uint8_t)(PYL_ITEM_COLS - n)), state) = 0;
	return buf;
}

static void CE_PylMenu(void)
{
	static char s_text[4][PYL_ITEM_COLS + 1];   /* g_menu[].text keeps pointing at them */
	char pct[8];
	uint16_t depth = CE_Depth_OnGrid();
	CeItem_t items[6] = {
		{ "Stack Details", CE_Pyl_Show },
		{ "Per-Module Details", CE_Mod_Show },
		{ 0, CE_ProtMenu_Open },
		{ 0, CE_TempMenu_Open },
		{ 0, CE_SoftMenu_Open },
		{ 0, CE_LowBat_Open },
	};

	if (depth > g_bmsNow.depthOffGrid || g_storageMode == WORKMODE_PEAK_SHAVING)
		depth = g_bmsNow.depthOffGrid;       /* the DSPs stop there; Peak Shaving looks at nothing else (EnergyMode_4) */
	if (CE_LowBat_Applies() && g_bmsNow.x24 != 0 && depth <= 100)   /* x24 0: never read from the DSPs */
		*CE_Str(CE_Dec(pct, depth, 0), "%") = 0;
	else
		*CE_Str(pct, "--") = 0;
	items[2].text = CE_PylMenu_Item(s_text[0], "Cell Volt Protection", s_protOn ? "ON" : "OFF");
	items[3].text = CE_PylMenu_Item(s_text[1], "Cell Temp Protection", s_tempOn ? "ON" : "OFF");
	items[4].text = CE_PylMenu_Item(s_text[2], "Soft Charge", s_softOn ? "ON" : "OFF");
	items[5].text = CE_PylMenu_Item(s_text[3], "Low Battery Limits", pct);
	CE_List_Show(CE_PylMenu, items, sizeof items / sizeof items[0], CE_PylMenu_Back);
	if (g_bms.type != BATTYPE_PYLON)
		LCD_DrawText(0, 8, "Battery type is not PYLON", 0);
}

static void CE_PylMenu_Open(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	CE_PylMenu();
}


/* 1 when a BCD hh << 8 | mm is not a time 00:00 .. 23:59 */
static int CE_BcdTimeBad(uint16_t hhmm)
{
	return (hhmm >> 8) > 0x23 || (hhmm & 0xFF) > 0x59 || (hhmm & 0x0F) > 9 || ((hhmm >> 8) & 0x0F) > 9;
}

/* ---- Timing Mode: three windows, each one Charge, Discharge or Auto ----
 *
 * Replaces the original editor (all six values on one screen, 24 digits in a row, OK to the
 * next digit) behind Work Mode Set -> Timing Mode:
 *   Overview: the three windows with type, ON/OFF, times and power, and what the inverter does
 *     now; OK opens a window. Selecting Timing Mode makes it the work mode at once (if the saved
 *     windows are refused, the reason is shown; saving a window activates it).
 *   Window: Window OFF / Charge / Discharge / Auto (OK steps through them), Start, End, Power
 *     (not used by OFF and Auto: shown "--", OK does nothing on it, the value is kept). OK on a
 *     value starts the digit editor for that value only (Up/Down: digit, OK: next digit, Back:
 *     previous digit, Back on the first: cancel). "Save" stores the window after the checks;
 *     Back on the window drops its changes.
 * Windows 1 and 2 are the original's charge and discharge window: their values stay where the
 * original keeps them (g_timingCfg, EEPROM 0x2010, Modbus 0x1201..0x1206), with their ON/OFF,
 * and their types are Charge and Discharge until changed: the settings of an earlier version
 * carry over as they were. Window 3 is the Community Edition's own (CE_TM3_ADDR): Discharge,
 * OFF until switched ON.
 * A window that is OFF counts as no window: in its time the inverter is in standby (Sofar's
 * 0 W discharge still runs the power stage). An Auto window does what work mode Auto does
 * (EnergyMode_0, which EnergyMode_2 runs first anyway), with both powers to the DSPs 0.
 * Windows that are ON must not overlap, whatever their types. The overlap rule is the original's: the end minute belongs to the window, so
 * 06:00-15:00 and 15:00-17:00 overlap.
 * Hooks: EnergyMode_2 (CE_Timing_Command), WorkMode_Set and WorkMode_Allowed (CE_Timing_Ok), 0x1201..0x1206
 * and 0x1200 = 2 over Modbus (CE_Timing_WritePending, CE_Timing_TakePending), the
 * home screen's reason (CE_Tm_OffNow), Modbus CE_REG_TM_* (CE_ReadHoldingReg, CE_WriteHoldingReg).
 *   EEPROM CE_TMON_ADDR (+0x4000): 'C' 'E'  on  0x36  ext  0x36 + ext  0  0x36 + on
 *     on: bit 0 window 1 ON, bit 1 window 2 ON (CE 1.4 and 1.5 read this byte alone);
 *     ext: bits 0..2 the types of windows 1..3 (1 = discharge), bit 3 window 3 ON.
 *     byte 6 (after CE 4.0; not read before): 0xA0 | bits 0..2 the windows that are Auto. An Auto
 *     window is written OFF in on / ext, so a version that does not know Auto keeps it OFF. No
 *     check sum covers byte 6; the 0xA0 tag guards it.
 *     No record: windows 1 and 2 ON, as in the original. ext not valid (a record of CE 1.4 or
 *     1.5): the types Charge, Discharge, Discharge, window 3 OFF.
 *   EEPROM CE_TM3_ADDR (+0x4000): 'C' 'E'  start hh mm  end hh mm (BCD)  power in W (high
 *     byte first). Not valid: 00:00 - 00:00, 0 W. */
#define CE_TMON_ADDR 0x3E40
#define CE_TM3_ADDR  0x3E80
#define CE_TM_WINS   3
#define CE_POWER_MAX_W 3000                  /* the largest power Timing Mode and Run Once take */
#define NO_DIGIT     0xFF                    /* s_tmDigit, s_roDigit: no value is being edited */
#define CE_TM_TYPES  6                       /* the types until changed: Charge, Discharge, Discharge */

/* g_timingCfg (TimingCfg_t): start, end, power of window 1; the same of window 2 */

static uint8_t s_tmOn = 3;                   /* bit n: window n + 1 is ON */
static uint8_t s_tmType = CE_TM_TYPES;       /* bit n: window n + 1 discharges, else it charges;
                                              * bit n + 4: window n + 1 is Auto (then it is ON) */
#define CE_TM_AUTO(t, w) ((t) >> ((w) + 4) & 1)
/* window w uses no power: OFF or Auto; its power p is shown "--" and kept, unless it is above 3000 W,
 * which Save refuses (it then stays shown and editable) */
#define CE_TM_NOPOWER(on, t, w, p) ((!((on) >> (w) & 1) || CE_TM_AUTO(t, w)) && (p) <= CE_POWER_MAX_W)
/* window w is ON with start = end (v: start, end, power per window): the energy manager would make it
 * one minute, Sofar's overlap test all day; refused everywhere (menu Save, 0x1200 = 2, 0x1287) */
#define CE_TM_EMPTY(on, v, w) (((on) >> (w) & 1) && (v)[(w) * 3] == (v)[(w) * 3 + 1])
static uint16_t s_tm3[3];                    /* window 3: start, end (BCD hh << 8 | mm), power (W) */
static uint16_t s_tmEdit[3 * CE_TM_WINS];    /* the values being edited: start, end, power per window */
static uint8_t s_tmEditOn, s_tmEditType;
static uint8_t s_tmWin;                      /* the window being edited, 0..2 */
static uint8_t s_tmDigit = NO_DIGIT;         /* 0..3 while a value is edited, 0xFF choosing a line */
static uint8_t s_tmDig[4];
/* Modbus: the values written to CE_REG_TM_ON..CE_REG_TM3_POWER, taken over by CE_REG_TM_APPLY */
static uint8_t s_tmRegOn, s_tmRegType;
static uint16_t s_tmReg3[3];
static uint8_t s_tmRegStaged;                /* something was written and not yet taken over or dropped */
static uint32_t s_tmRegTick;                 /* OSTime of the last of those writes */
/* Modbus: windows 1 and 2 as written to 0x1201..0x1206, in the order and form of g_timingCfg; taken over by
 * 0x1200 = 2 only (CE_Timing_TakePending). Bit i of the mask: field i was written, the others are the saved ones.
 * No time limit, and kept when 0x1200 = 2 is refused, as in Sofar's firmware; dropped by the menu
 * (Timing Mode selected or saved) and by a restart. */
static uint16_t s_tmPend[6];
static uint8_t s_tmPendSet;
#define CE_TMREG_TICKS (60UL * OS_TICKS_PER_SEC)   /* written values not taken over by then are dropped */

/* value i (0 start, 1 end, 2 power) of window w as saved */
static uint16_t CE_TmVal(uint8_t w, uint8_t i)
{
	return w < 2 ? g_timingCfg[w * 3 + i].val : s_tm3[i];
}

/* The staging is written by Task07 (RS485) and Task10 (Wi-Fi), each of which may preempt the other:
 * every change of it, and the check and take-over of CE_TmReg_Apply, runs in one critical section. */
static void CE_TmReg_Reset(void)
{
	uint8_t i;

	OS_ENTER_CRITICAL();
	s_tmRegOn = s_tmOn;
	s_tmRegType = s_tmType;
	for (i = 0; i < 3; i++)
		s_tmReg3[i] = s_tm3[i];
	s_tmRegStaged = 0;
	OS_EXIT_CRITICAL();
}

static void CE_TmOn_Load(void)
{
	uint8_t r[8];
	uint8_t k;
	uint16_t s, e, p;

	for (k = 0; k < 2; k++)
		if (Eeprom_Read(r, CE_TMON_ADDR + k * EE_MIRROR, 8) == 0 && r[0] == 'C' && r[1] == 'E'
			&& r[2] <= 3 && r[3] == 0x36 && r[7] == 0x36 + r[2])
		{
			s_tmOn = r[2];
			if (r[4] <= 15 && r[5] == 0x36 + r[4])
			{
				s_tmType = r[4] & 7;
				s_tmOn |= (uint8_t)((r[4] >> 1) & 4);
				if ((r[6] & 0xF8) == 0xA0)       /* the Auto windows: ON */
				{
					s_tmType |= (uint8_t)((r[6] & 7) << 4);
					s_tmOn |= (uint8_t)(r[6] & 7);
				}
			}
			break;
		}
	for (k = 0; k < 2; k++)
		if (Eeprom_Read(r, CE_TM3_ADDR + k * EE_MIRROR, 8) == 0 && r[0] == 'C' && r[1] == 'E')
		{
			s = (uint16_t)(r[2] << 8 | r[3]);
			e = (uint16_t)(r[4] << 8 | r[5]);
			p = (uint16_t)(r[6] << 8 | r[7]);
			if (!CE_BcdTimeBad(s) && !CE_BcdTimeBad(e) && p <= CE_POWER_MAX_W)
			{
				s_tm3[0] = s;
				s_tm3[1] = e;
				s_tm3[2] = p;
				break;
			}
		}
	CE_TmReg_Reset();
}

/* The Timing records from RAM. Two saves can run at once (the menu, RS485 and the Wi-Fi port each take
 * their values into RAM under the lock and write the EEPROM after it): a record built from older values
 * written last would leave the EEPROM behind RAM until the next restart. So each record is built under
 * the lock (never half of one save, half of another) and, after it is written, built again: when RAM
 * changed meanwhile it is written once more (at most 3 times, so that it ends; only 3 changes within one
 * save could still leave the older record). */
static void CE_TmOn_Build(uint8_t *r)
{
	uint8_t aut = (uint8_t)(s_tmType >> 4 & 7);
	uint8_t on = (uint8_t)(s_tmOn & ~aut);   /* Auto windows OFF for a version without Auto */

	r[0] = 'C';
	r[1] = 'E';
	r[2] = on & 3;
	r[3] = 0x36;
	r[4] = (uint8_t)((s_tmType & 7) | (on & 4) << 1);
	r[6] = aut ? (uint8_t)(0xA0 | aut) : 0;
	r[5] = (uint8_t)(0x36 + r[4]);
	r[7] = (uint8_t)(0x36 + r[2]);
}

static void CE_Tm3_Build(uint8_t *r)
{
	uint8_t i;

	r[0] = 'C';
	r[1] = 'E';
	for (i = 0; i < 3; i++)
	{
		r[2 + 2 * i] = (uint8_t)(s_tm3[i] >> 8);
		r[3 + 2 * i] = (uint8_t)s_tm3[i];
	}
}

static void CE_Tm_Build(uint8_t on, uint8_t *r)
{
	OS_ENTER_CRITICAL();
	if (on)
		CE_TmOn_Build(r);
	else
		CE_Tm3_Build(r);
	OS_EXIT_CRITICAL();
}

/* on: the ON / type record (CE_TMON_ADDR), else the three windows (CE_TM3_ADDR) */
static void CE_Tm_SaveRec(uint8_t on)
{
	uint8_t r[8], now[8], k;

	CE_Tm_Build(on, r);
	for (k = 0; k < 3; k++)
	{
		CE_Rec_Save(r, on ? CE_TMON_ADDR : CE_TM3_ADDR, 8);
		CE_Tm_Build(on, now);
		if (memcmp(r, now, 8) == 0)
			return;
		memcpy(r, now, 8);
	}
}

static void CE_TmOn_Save(void)
{
	CE_Tm_SaveRec(1);
}

static void CE_Tm3_Save(void)
{
	CE_Tm_SaveRec(0);
}

/* the original's window test (energy manager): the end minute belongs to the window */
static int CE_Tm_In(uint16_t s, uint16_t e, uint16_t now)
{
	return (now >= s && now <= e) || (s > e && (now >= s || now <= e));
}

/* the original's overlap test (Timing_CheckWindows), on BCD hh << 8 | mm */
static int CE_Tm_Overlap(uint16_t cs, uint16_t ce, uint16_t ds, uint16_t de)
{
	if (cs <= ce && ((ds >= cs && ds <= ce) || (de >= cs && de <= ce)))
		return 1;
	if (cs >= ce && (ds >= cs || ds <= ce || de >= cs || de <= ce))
		return 1;
	if (ds <= de && ((cs >= ds && cs <= de) || (ce >= ds && ce <= de)))
		return 1;
	if (ds >= de && (cs >= ds || cs <= de || ce >= ds || ce <= de))
		return 1;
	return 0;
}

/* two windows that are ON (bits of on) overlap: (first + 1) << 4 | (second + 1); none: 0.
 * v: start, end, power of the three windows */
static uint8_t CE_Tm_Clash(uint8_t on, const uint16_t *v)
{
	uint8_t a, b;

	for (a = 0; a < CE_TM_WINS; a++)
		for (b = (uint8_t)(a + 1); b < CE_TM_WINS; b++)
			if ((on >> a & 1) && (on >> b & 1) && CE_Tm_Overlap(v[a * 3], v[a * 3 + 1], v[b * 3], v[b * 3 + 1]))
				return (uint8_t)((a + 1) << 4 | (b + 1));
	return 0;
}

/* CE_Tm_Merge, after the original's range checks (Timing_CheckWindows, src/app/timing_get.c): windows 1 and 2
 * as given (BCD), window 3 and ON/OFF as saved; 1 = no two windows that are ON overlap and none
 * that is ON has start = end (the original refused that too: both windows were always ON) */
int CE_Timing_WindowsOk(uint16_t s1, uint16_t e1, uint16_t s2, uint16_t e2)
{
	uint16_t v[3 * CE_TM_WINS];

	v[0] = s1;
	v[1] = e1;
	v[3] = s2;
	v[4] = e2;
	v[6] = s_tm3[0];
	v[7] = s_tm3[1];
	v[2] = v[5] = v[8] = 0;
	return !CE_Tm_Clash(s_tmOn, v) && !CE_TM_EMPTY(s_tmOn, v, 0) && !CE_TM_EMPTY(s_tmOn, v, 1)
		&& !CE_TM_EMPTY(s_tmOn, v, 2);
}

/* hh, mm (checked by the caller) as BCD hh << 8 | mm */
static uint16_t CE_ToBcdTime(uint8_t h, uint8_t m)
{
	return (uint16_t)((h / 10) << 12 | (h % 10) << 8 | (m / 10) << 4 | (m % 10));
}

/* Modbus_WriteHoldingReg, 0x1201..0x1206 (Task07 and Task10): 1 = refused; the ranges of
 * Sofar's TouEdit_SplitValue */
uint8_t CE_Timing_WritePending(uint16_t reg, uint16_t val)
{
	static const uint8_t field[6] = {        /* the registers have the two powers last */
		TIMINGCFG_CHG_START, TIMINGCFG_CHG_END, TIMINGCFG_DIS_START, TIMINGCFG_DIS_END,
		TIMINGCFG_CHG_POWER, TIMINGCFG_DIS_POWER
	};
	uint8_t i = field[reg - REG_TIMING_CHG_START];
	uint8_t h = (uint8_t)(val >> 8), m = (uint8_t)val;

	if (i == TIMINGCFG_CHG_POWER || i == TIMINGCFG_DIS_POWER)
	{
		if (val > CE_POWER_MAX_W)
			return 1;
	}
	else
	{
		if (h > 23 || m > 59)
			return 1;
		val = CE_ToBcdTime(h, m);
	}
	OS_ENTER_CRITICAL();
	s_tmPend[i] = val;
	s_tmPendSet |= (uint8_t)(1 << i);
	OS_EXIT_CRITICAL();
	return 0;
}

/* windows 1 and 2 (v, as g_timingCfg): the saved ones, with pend the written values in their place; 1 = valid.
 * Called in a critical section. */
static int CE_Tm_Merge(uint16_t *v, uint8_t pend)
{
	uint8_t i;

	for (i = 0; i < 6; i++)
	{
		v[i] = pend && (s_tmPendSet >> i & 1) ? s_tmPend[i] : g_timingCfg[i].val;
		if (i % 3 == 2 ? v[i] > CE_POWER_MAX_W : (v[i] >> 8) > 0x23 || (v[i] & 0xFF) > 0x59)
			return 0;
	}
	return CE_Timing_WindowsOk(v[TIMINGCFG_CHG_START], v[TIMINGCFG_CHG_END], v[TIMINGCFG_DIS_START], v[TIMINGCFG_DIS_END]);
}

int CE_Timing_Ok(uint8_t pend)
{
	uint16_t v[6];
	int ok;

	OS_ENTER_CRITICAL();
	ok = CE_Tm_Merge(v, pend);
	OS_EXIT_CRITICAL();
	return ok;
}

/* Task08, up to a second after 0x1200 = 2 was accepted: checked again, the values may have changed since. Check
 * and take-over in one critical section, as in CE_TmReg_Apply; the EEPROM after, in WorkMode_Set. */
int CE_Timing_TakePending(void)
{
	uint16_t v[6];
	uint8_t i;
	int ok;

	OS_ENTER_CRITICAL();
	ok = CE_Tm_Merge(v, 1);
	if (ok)
	{
		for (i = 0; i < 6; i++)
			g_timingCfg[i].val = v[i];
		s_tmPendSet = 0;
	}
	OS_EXIT_CRITICAL();
	return ok;
}

/* Both copies are compared, not only what changed in RAM: Sofar's code wrote all six at every selection, which
 * also repaired a copy that a failed write had left behind. Written from g_timingCfg itself, not from a
 * copy: two saves at once (the menu, Modbus) then end with what RAM holds. */
void CE_Timing_Save(void)
{
	uint16_t ee, addr;
	uint8_t i, k;

	for (i = 0; i < 6; i++)
		for (k = 0; k < 2; k++)
		{
			addr = (uint16_t)(EE_TIMING + i * 2 + k * EE_MIRROR);
			if (Eeprom_Read(&ee, addr, 2) != 0 || ee != g_timingCfg[i].val)
				Eeprom_Write(&g_timingCfg[i], addr, 2);
		}
}

static uint16_t CE_Tm_Now(void)
{
	return (uint16_t)(g_clockBcd.min + (g_clockBcd.hour << 8));
}

/* EnergyMode_2 (src/app/energy_mode1.c): the first window that is ON and holds the time;
 * TMCMD_...; *power set for charge and discharge; TMCMD_NONE = standby */
int CE_Timing_Command(uint16_t *power)
{
	uint16_t now = CE_Tm_Now();
	uint16_t v[3 * CE_TM_WINS];
	uint8_t w, on, type;

	OS_ENTER_CRITICAL();                     /* the menu (Task06) and Modbus (Task07, Task10) change all of it together */
	on = s_tmOn;
	type = s_tmType;
	for (w = 0; w < 3 * CE_TM_WINS; w++)
		v[w] = CE_TmVal((uint8_t)(w / 3), (uint8_t)(w % 3));
	OS_EXIT_CRITICAL();
	for (w = 0; w < CE_TM_WINS; w++)
		if ((on >> w & 1) && CE_Tm_In(v[w * 3], v[w * 3 + 1], now))
		{
			if (CE_TM_AUTO(type, w))
				return TMCMD_AUTO;
			*power = v[w * 3 + 2];
			return (type >> w & 1) ? TMCMD_DISCHARGE : TMCMD_CHARGE;
		}
	return TMCMD_NONE;
}

/* now inside a window that is OFF (for the home screen's reason); a window whose start and end
 * are equal is not set up and does not count */
int CE_Tm_OffNow(void)
{
	uint16_t now = CE_Tm_Now();
	uint8_t w;

	for (w = 0; w < CE_TM_WINS; w++)
		if (!(s_tmOn >> w & 1) && CE_TmVal(w, 0) != CE_TmVal(w, 1) && CE_Tm_In(CE_TmVal(w, 0), CE_TmVal(w, 1), now))
			return 1;
	return 0;
}

/* the lines of the window screen */
enum { TMLINE_WINDOW, TMLINE_START, TMLINE_END, TMLINE_POWER, TMLINE_SAVE };

/* ---- Timing Mode over Modbus (CE_REG_TM_*, me3k_enums.h) ---- */

static uint16_t CE_Tm_BcdToBin(uint16_t v)
{
	return (uint16_t)((((v >> 12) & 0x0F) * 10 + ((v >> 8) & 0x0F)) << 8 | (((v >> 4) & 0x0F) * 10 + (v & 0x0F)));
}

/* CE_ReadHoldingReg: the saved values (not those written but not yet applied) */
static uint16_t CE_Timing_RegValue(uint16_t reg)
{
	switch (reg)
	{
	case CE_REG_TM_ON:     return s_tmOn;
	case CE_REG_TM_TYPE:   return s_tmType;
	case CE_REG_TM3_START: return CE_Tm_BcdToBin(s_tm3[0]);
	case CE_REG_TM3_END:   return CE_Tm_BcdToBin(s_tm3[1]);
	case CE_REG_TM3_POWER: return s_tm3[2];
	default:               return 0;
	}
}

/* CE_REG_TM_APPLY: the written values with windows 1 and 2 as saved; refused (and the written
 * values dropped) when two windows that are ON overlap or one that is ON has start = end. The
 * energy manager takes them at its next run (once a minute). */
static int CE_TmReg_Apply(void)
{
	uint16_t v[3 * CE_TM_WINS];
	uint8_t i, changed = 0, onChanged = 0, ok;

	/* the check and the take-over in one critical section (pure arithmetic): the other port cannot
	 * change the staged values in between, and CE_Timing_Command (Task09) takes the RAM all at once;
	 * the EEPROM (blocking) after */
	OS_ENTER_CRITICAL();
	s_tmRegType &= (uint8_t)~((~s_tmRegOn & 7) << 4);   /* Auto only on a window that is ON */
	for (i = 0; i < 6; i++)
		v[i] = g_timingCfg[i].val;
	for (i = 0; i < 3; i++)
		v[6 + i] = s_tmReg3[i];
	ok = !CE_Tm_Clash(s_tmRegOn, v) && !CE_TM_EMPTY(s_tmRegOn, v, 0) && !CE_TM_EMPTY(s_tmRegOn, v, 1)
		&& !CE_TM_EMPTY(s_tmRegOn, v, 2);
	if (ok)
	{
		for (i = 0; i < 3; i++)
			if (s_tm3[i] != s_tmReg3[i])
				changed = 1;
		onChanged = s_tmOn != s_tmRegOn || s_tmType != s_tmRegType;
		for (i = 0; i < 3; i++)
			s_tm3[i] = s_tmReg3[i];
		s_tmOn = s_tmRegOn;
		s_tmType = s_tmRegType;
		s_tmRegStaged = 0;                   /* taken over */
	}
	else
		CE_TmReg_Reset();                    /* refused: the written values dropped */
	OS_EXIT_CRITICAL();
	if (!ok)
		return 0;
	if (changed)
		CE_Tm3_Save();
	if (onChanged)
		CE_TmOn_Save();
	return 1;
}

/* Modbus_WriteHoldingReg (src/app/modbus_writeholding.c) for a register it does not know:
 * the Timing registers of the Community Edition's block; 2 (illegal address) for every other
 * register, the rest of the block included (read only). 3 = bad value or refused, 7 = locked
 * while the Work Mode menu is open (as Sofar's 0x1200..0x1210). */
uint8_t CE_WriteHoldingReg(uint16_t reg, uint16_t val)
{
	uint8_t h = (uint8_t)(val >> 8), m = (uint8_t)val;
	uint8_t expired;

	if (reg >= CE_REG_MOD_CMD)
		return CE_Mb_WriteReg(reg, val);         /* per-module data, 0x1300.. */
	if (reg < CE_REG_TM_ON || reg > CE_REG_TM_APPLY)
		return MB_EX_BAD_REG;
	if (g_sysFlags.b3.inWorkMode)
		return MB_EX_LOCKED;
	OS_ENTER_CRITICAL();
	expired = s_tmRegStaged && OSTime - s_tmRegTick > CE_TMREG_TICKS;
	if (expired)
		CE_TmReg_Reset();                        /* left by a client that did not finish: not for another one */
	OS_EXIT_CRITICAL();
	if (expired && reg == CE_REG_TM_APPLY)
		return MB_EX_BAD_VALUE;                  /* what was written has expired: say so */
	switch (reg)
	{
	case CE_REG_TM_ON:
	case CE_REG_TM_TYPE:
		if (reg == CE_REG_TM_ON ? val > 7 : (val & ~0x77) != 0)   /* types: bits 0..2, Auto bits 4..6 */
			goto bad;
		OS_ENTER_CRITICAL();                     /* left after the switch, with the time and the mark */
		if (reg == CE_REG_TM_ON)
			s_tmRegOn = (uint8_t)val;
		else
			s_tmRegType = (uint8_t)val;
		break;
	case CE_REG_TM3_START:
	case CE_REG_TM3_END:
		if (h > 23 || m > 59)
			goto bad;
		OS_ENTER_CRITICAL();
		s_tmReg3[reg - CE_REG_TM3_START] = CE_ToBcdTime(h, m);
		break;
	case CE_REG_TM3_POWER:
		if (val > CE_POWER_MAX_W)
			goto bad;
		OS_ENTER_CRITICAL();
		s_tmReg3[2] = val;
		break;
	default:                                     /* CE_REG_TM_APPLY */
		if (val != 1 || !CE_TmReg_Apply())
			goto bad;
		return 0;
	}
	s_tmRegTick = OSTime;
	s_tmRegStaged = 1;
	OS_EXIT_CRITICAL();
	return 0;
bad:
	CE_TmReg_Reset();                            /* an exception: nothing that was written is kept */
	return MB_EX_BAD_VALUE;
}

static char *CE_Tm_Time(char *p, uint16_t v)
{
	*p++ = (char)('0' + ((v >> 12) & 0x0F));
	*p++ = (char)('0' + ((v >> 8) & 0x0F));
	*p++ = ':';
	*p++ = (char)('0' + ((v >> 4) & 0x0F));
	*p++ = (char)('0' + (v & 0x0F));
	return p;
}

/* what window w does: "OFF", "Charge", "Discharge" or "Auto" */
static const char *CE_Tm_Mode(uint8_t on, uint8_t types, uint8_t w)
{
	return !(on >> w & 1) ? "OFF" : CE_TM_AUTO(types, w) ? "Auto" : (types >> w & 1) ? "Discharge" : "Charge";
}

static void CE_TmMenu(void);
static void CE_TmWin(void);
static int CE_Tm_Activate(void);

/* checks of the values being edited; 0 = fine, else the text (l1, l2, l3) and the window and
 * line to correct */
static int CE_Tm_Check(const char **l1, const char **l2, char *l3, uint8_t *field, uint8_t *win)
{
	static char s_l1[PYL_COLS + 1];
	uint8_t w, i, c, a, b;
	char *p;

	*l1 = s_l1;
	*l2 = "";
	*l3 = 0;
	for (w = 0; w < CE_TM_WINS; w++)
	{
		p = CE_Str(s_l1, "Window ");
		*p++ = (char)('1' + w);
		*p++ = ' ';
		*field = 0xFF;
		for (i = 0; i < 2; i++)
			if (CE_BcdTimeBad(s_tmEdit[w * 3 + i]))
			{
				*CE_Str(p, i ? "end is not" : "start is not") = 0;
				*l2 = "a time (00:00 .. 23:59).";
				*field = (uint8_t)(TMLINE_START + i);
				break;
			}
		if (*field == 0xFF && s_tmEdit[w * 3 + 2] > CE_POWER_MAX_W)
		{
			*CE_Str(p, "power is above") = 0;
			*l2 = "3000 W.";
			*field = TMLINE_POWER;
		}
		if (*field == 0xFF && CE_TM_EMPTY(s_tmEditOn, s_tmEdit, w))
		{
			*CE_Str(p, "start and end") = 0;
			*l2 = "are equal.";
			*field = TMLINE_END;
		}
		if (*field != 0xFF)
		{
			*win = w;
			return 1;
		}
	}
	c = CE_Tm_Clash(s_tmEditOn, s_tmEdit);
	if (!c)
		return 0;
	a = (uint8_t)((c >> 4) - 1);
	b = (uint8_t)((c & 0x0F) - 1);
	p = CE_Str(s_l1, "Windows ");
	*p++ = (char)('1' + a);
	p = CE_Str(p, " and ");
	*p++ = (char)('1' + b);
	*CE_Str(p, " overlap") = 0;
	*l2 = "(the end minute counts).";
	*field = TMLINE_START;
	*win = s_tmWin == a || s_tmWin == b ? s_tmWin : b;
	if (s_tmEdit[b * 3] == s_tmEdit[a * 3 + 1] || s_tmEdit[a * 3] == s_tmEdit[b * 3 + 1])
	{
		/* back to back: suggest the next minute as the start of the later one */
		uint8_t n = s_tmEdit[b * 3] == s_tmEdit[a * 3 + 1] ? b : a;
		uint16_t e = s_tmEdit[(n == b ? a : b) * 3 + 1];
		uint8_t h = (uint8_t)((e >> 12) * 10 + ((e >> 8) & 0x0F)), m = (uint8_t)(((e >> 4) & 0x0F) * 10 + (e & 0x0F));

		if (++m == 60)
		{
			m = 0;
			h = (uint8_t)((h + 1) % 24);
		}
		*win = n;
		p = CE_Str(l3, "Start window ");
		*p++ = (char)('1' + n);
		p = CE_Tm_Time(CE_Str(p, " at "), CE_ToBcdTime(h, m));
		*p = 0;
	}
	return 1;
}

static void CE_Tm_StoreAll(void)
{
	uint8_t i, changed = 0, onChanged, cfg = 0;

	OS_ENTER_CRITICAL();                     /* as in CE_TmReg_Apply: compare and take all the RAM at once,
	                                          * the EEPROM after (a save over Modbus in between is seen) */
	for (i = 0; i < 6; i++)
		if (g_timingCfg[i].val != s_tmEdit[i])
			cfg |= (uint8_t)(1 << i);
	for (i = 0; i < 3; i++)
		if (s_tm3[i] != s_tmEdit[6 + i])
			changed = 1;
	onChanged = s_tmOn != s_tmEditOn || s_tmType != s_tmEditType;
	for (i = 0; i < 6; i++)
		g_timingCfg[i].val = s_tmEdit[i];
	for (i = 0; i < 3; i++)
		s_tm3[i] = s_tmEdit[6 + i];
	s_tmOn = s_tmEditOn;
	s_tmType = s_tmEditType;
	s_tmPendSet = 0;                         /* 0x1201..0x1206 written before: the menu's values win */
	OS_EXIT_CRITICAL();
	for (i = 0; i < 6; i++)
		if (cfg >> i & 1)
			CE_Rec_Save(&g_timingCfg[i], (uint16_t)(EE_TIMING + i * 2), 2);   /* Sofar's own place and copy */
	if (changed)
		CE_Tm3_Save();
	if (onChanged)
		CE_TmOn_Save();
	CE_TmReg_Reset();
}

/* the saved windows into the editor */
static void CE_Tm_EditLoad(void)
{
	uint8_t i;

	for (i = 0; i < 3 * CE_TM_WINS; i++)
		s_tmEdit[i] = CE_TmVal((uint8_t)(i / 3), (uint8_t)(i % 3));
	s_tmEditOn = s_tmOn;
	s_tmEditType = s_tmType;
}

static void CE_Tm_ToOverview(void)
{
	s_tmDigit = NO_DIGIT;
	g_menuSel = s_tmWin;
	CE_TmMenu();
}

/* "Not saved": OK back into the window with the entries kept, Back drops them */
static void CE_Tm_Refused(const char *head, const char *l1, const char *l2, const char *l3, Fn_t ok)
{
	g_menuSel = g_menuLast = 0;
	g_menu[0].ok = ok;
	g_menu[0].back = CE_Tm_ToOverview;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	LCD_Clear();
	LCD_DrawText(0, 1, head, 0);
	LCD_DrawText(0, 3, l1, 0);
	LCD_DrawText(0, 4, l2, 0);
	LCD_DrawText(0, 5, l3, 0);
	LCD_DrawText(0, 7, ok == CE_Tm_ToOverview ? "OK, Back: return" : "OK: correct the entries", 0);
	if (ok != CE_Tm_ToOverview)
		LCD_DrawText(0, 8, "Back: discard the changes", 0);
}

static uint8_t s_tmRetryField;

static void CE_Tm_Retry(void)
{
	s_tmDigit = NO_DIGIT;
	g_menuSel = s_tmRetryField;
	CE_TmWin();
}

/* ---- the window: lines 0 Window (OFF / Charge / Discharge / Auto), 1 Start, 2 End, 3 Power, 4 Save ---- */

static uint8_t CE_Tm_DigitMax(uint8_t f, uint8_t i)
{
	if (f == TMLINE_POWER)                       /* power 0000..3000 */
		return i == 0 ? 3 : (s_tmDig[0] >= 3 ? 0 : 9);
	switch (i)                                   /* time hh:mm */
	{
	case 0: return 2;
	case 1: return s_tmDig[0] >= 2 ? 3 : 9;
	case 2: return 5;
	default: return 9;
	}
}

static void CE_TmWin_Draw(void)
{
	static const char *const label[4] = { "Window", "Start", "End", "Power" };
	char line[PYL_COLS + 1];
	char *p;
	uint8_t f, i;
	uint16_t v;

	for (f = 0; f < 4; f++)
	{
		p = CE_Pad(line, CE_Str(line, label[f]), 17);
		v = f ? s_tmEdit[s_tmWin * 3 + f - 1] : 0;
		if (f == TMLINE_WINDOW)
			p = CE_Str(p, CE_Tm_Mode(s_tmEditOn, s_tmEditType, s_tmWin));
		else if (s_tmDigit != NO_DIGIT && f == g_menuSel)
		{
			for (i = 0; i < 4; i++)              /* the digits being edited */
			{
				if (f < TMLINE_POWER && i == 2)
					*p++ = ':';
				*p++ = (char)('0' + s_tmDig[i]);
			}
			if (f == TMLINE_POWER)
				p = CE_Str(p, " W");
		}
		else if (f < TMLINE_POWER)
			p = CE_Tm_Time(p, v);
		else if (CE_TM_NOPOWER(s_tmEditOn, s_tmEditType, s_tmWin, v))
			p = CE_Str(p, "--");                 /* OFF or Auto: no power */
		else
			p = CE_Str(CE_Dec(p, v, 0), " W");
		p = CE_Pad(line, p, PYL_COLS);
		*p = 0;
		LCD_DrawText(0, (uint8_t)(2 + f), line, s_tmDigit == NO_DIGIT && f == g_menuSel);
		if (s_tmDigit != NO_DIGIT && f == g_menuSel)
		{
			char d[2] = { (char)('0' + s_tmDig[s_tmDigit]), 0 };

			LCD_DrawText((uint8_t)(17 + s_tmDigit + (f < TMLINE_POWER && s_tmDigit >= 2)), (uint8_t)(2 + f), d, 1);
		}
	}
	p = CE_Pad(line, CE_Str(line, "Save"), PYL_COLS);
	*p = 0;
	LCD_DrawText(0, 6, line, s_tmDigit == NO_DIGIT && g_menuSel == TMLINE_SAVE);
	if (s_tmDigit == NO_DIGIT)
	{
		CE_Line(7, line, CE_Str(line, ""));
		CE_Line(8, line, CE_Str(line, "OK: change   Back: cancel"));
	}
	else
	{
		CE_Line(7, line, CE_Str(line, "Up, Down: digit  OK: next"));
		CE_Line(8, line, CE_Str(line, "Back: previous digit"));
	}
}

static void CE_TmWin_UpDown(void)
{
	uint8_t f = g_menuSel, mx, i;

	if (s_tmDigit == NO_DIGIT)
	{
		CE_ListStep();
		CE_TmWin_Draw();
		return;
	}
	mx = CE_Tm_DigitMax(f, s_tmDigit);
	if (g_key == KEY_UP)
		s_tmDig[s_tmDigit] = s_tmDig[s_tmDigit] >= mx ? 0 : s_tmDig[s_tmDigit] + 1;
	else if (g_key == KEY_DOWN)
		s_tmDig[s_tmDigit] = s_tmDig[s_tmDigit] == 0 || s_tmDig[s_tmDigit] > mx ? mx : s_tmDig[s_tmDigit] - 1;
	for (i = s_tmDigit + 1; i < 4; i++)          /* a later digit beyond its new range: down to it */
		if (s_tmDig[i] > CE_Tm_DigitMax(f, i))
			s_tmDig[i] = CE_Tm_DigitMax(f, i);
	CE_TmWin_Draw();
}

/* "Save": the checks, then store; refused -> the reason, OK back to the line to fix */
static void CE_TmWin_Save(void)
{
	const char *l1, *l2;
	char l3[PYL_COLS + 1];
	uint8_t field = 0, win = s_tmWin;

	if (CE_Tm_Check(&l1, &l2, l3, &field, &win))
	{
		s_tmWin = win;
		s_tmRetryField = field;
		CE_Tm_Refused("Not saved:", l1, l2, l3, CE_Tm_Retry);
		return;
	}
	CE_Tm_StoreAll();
	CE_Tm_Activate();                        /* if it was refused when selected */
	CE_Tm_ToOverview();
}

static void CE_TmWin_Ok(void)
{
	uint8_t f = g_menuSel;
	uint16_t v;

	if (s_tmDigit == NO_DIGIT && f == TMLINE_SAVE)
	{
		CE_TmWin_Save();
		return;
	}
	if (s_tmDigit == NO_DIGIT)
	{
		if (f == TMLINE_WINDOW)                      /* OFF -> Charge -> Discharge -> Auto -> OFF, at once */
		{
			uint8_t b = (uint8_t)(1 << s_tmWin);

			if (!(s_tmEditOn & b))
			{
				s_tmEditOn |= b;
				s_tmEditType &= (uint8_t)~(b | b << 4);
			}
			else if (s_tmEditType & b << 4)
			{
				s_tmEditOn &= (uint8_t)~b;      /* the type stays Discharge while OFF */
				s_tmEditType &= (uint8_t)~(b << 4);
			}
			else if (!(s_tmEditType & b))
				s_tmEditType |= b;
			else
				s_tmEditType |= (uint8_t)(b << 4);
		}
		else if (f == TMLINE_POWER && CE_TM_NOPOWER(s_tmEditOn, s_tmEditType, s_tmWin, s_tmEdit[s_tmWin * 3 + 2]))
			;                                        /* OFF or Auto: no power to edit */
		else
		{
			v = s_tmEdit[s_tmWin * 3 + f - 1];
			if (f < TMLINE_POWER)
			{
				s_tmDig[0] = (uint8_t)((v >> 12) & 0x0F);
				s_tmDig[1] = (uint8_t)((v >> 8) & 0x0F);
				s_tmDig[2] = (uint8_t)((v >> 4) & 0x0F);
				s_tmDig[3] = (uint8_t)(v & 0x0F);
			}
			else
			{
				if (v > CE_POWER_MAX_W)
					v = CE_POWER_MAX_W;
				s_tmDig[0] = (uint8_t)(v / 1000);
				s_tmDig[1] = (uint8_t)(v / 100 % 10);
				s_tmDig[2] = (uint8_t)(v / 10 % 10);
				s_tmDig[3] = (uint8_t)(v % 10);
			}
			for (s_tmDigit = 0; s_tmDigit < 4; s_tmDigit++)   /* a stored value out of range */
				if (s_tmDig[s_tmDigit] > CE_Tm_DigitMax(f, s_tmDigit))
					s_tmDig[s_tmDigit] = CE_Tm_DigitMax(f, s_tmDigit);
			s_tmDigit = 0;
		}
	}
	else if (s_tmDigit < 3)
		s_tmDigit++;
	else
	{
		if (f < TMLINE_POWER)
			v = (uint16_t)(s_tmDig[0] << 12 | s_tmDig[1] << 8 | s_tmDig[2] << 4 | s_tmDig[3]);
		else
			v = (uint16_t)(s_tmDig[0] * 1000 + s_tmDig[1] * 100 + s_tmDig[2] * 10 + s_tmDig[3]);
		s_tmEdit[s_tmWin * 3 + f - 1] = v;
		s_tmDigit = NO_DIGIT;
	}
	CE_TmWin_Draw();
}

static void CE_TmWin_Back(void)
{
	if (s_tmDigit != NO_DIGIT)
	{
		if (s_tmDigit == 0)
			s_tmDigit = NO_DIGIT;                /* cancel: the value stays as it was */
		else
			s_tmDigit--;
		CE_TmWin_Draw();
		return;
	}
	CE_Tm_ToOverview();                          /* cancel: the changes of this window are dropped */
}

static void CE_TmWin(void)
{
	char line[PYL_COLS + 1];
	char *p;
	uint8_t i, o, row = 0;

	g_curScreen = CE_TmWin;
	g_menuLast = TMLINE_SAVE;                    /* Window, Start, End, Power, Save */
	for (i = 0; i < 5; i++)
	{
		g_menu[i].ok = CE_TmWin_Ok;
		g_menu[i].back = CE_TmWin_Back;
		g_menu[i].down = g_menu[i].up = CE_TmWin_UpDown;
	}
	LCD_Clear();
	/* the title, and on the right the other two windows, so that their times can be avoided
	 * (an overlap is refused) */
	for (o = 0; o < CE_TM_WINS; o++)
	{
		if (o == s_tmWin)
			continue;
		p = line;
		if (row == 0)
		{
			p = CE_Str(line, "Window ");
			*p++ = (char)('1' + s_tmWin);
		}
		p = CE_Pad(line, p, 13);
		*p++ = (char)('1' + o);
		*p++ = ' ';
		if (s_tmEditOn >> o & 1)
			p = CE_Tm_Time(CE_Str(CE_Tm_Time(p, s_tmEdit[o * 3]), "-"), s_tmEdit[o * 3 + 1]);
		else
			p = CE_Str(p, "OFF");
		CE_Line(row++, line, p);
	}
	CE_TmWin_Draw();
}

/* ---- the overview ---- */

/* the last row, "Now: ...": also every second while the overview is open (Task08, CE_TmMenu) */
static void CE_TmMenu_Now(void)
{
	char line[PYL_COLS + 1];
	char *p;
	uint16_t pw = 0;
	int now = CE_Timing_Command(&pw);

	if (g_storageMode != WORKMODE_TIMING)
		p = CE_Str(line, "Correct a window, Save.");
	else if (now == TMCMD_CHARGE)
		p = CE_Str(CE_Dec(CE_Str(line, "Now: charge, "), pw, 0), " W");
	else if (now == TMCMD_DISCHARGE)
		p = CE_Str(CE_Dec(CE_Str(line, "Now: discharge, "), pw, 0), " W");
	else if (now == TMCMD_AUTO)
		p = CE_Str(line, "Now: Auto");                  /* the overview shows which window */
	else
		p = CE_Str(line, CE_Tm_OffNow() ? "Now: standby (window OFF)" : "Now: standby (no window)");
	CE_Line(8, line, p);
}

static void CE_TmMenu_Draw(void)
{
	char line[PYL_COLS + 1];
	char *p;
	uint8_t w, active = g_storageMode == WORKMODE_TIMING;

	p = CE_Str(line, "Timing Mode");
	if (!active)
		p = CE_Str(CE_Pad(line, p, 14), "(not active)");
	CE_Line(0, line, p);
	for (w = 0; w < CE_TM_WINS; w++)
	{
		p = CE_Str(line, "Window ");
		*p++ = (char)('1' + w);
		p = CE_Str(CE_Pad(line, p, 17), CE_Tm_Mode(s_tmOn, s_tmType, w));
		p = CE_Pad(line, p, PYL_COLS);
		*p = 0;
		LCD_DrawText(0, (uint8_t)(1 + w * 2), line, g_menuSel == w);
		p = CE_Tm_Time(CE_Str(line, "  "), CE_TmVal(w, 0));
		p = CE_Tm_Time(CE_Str(p, " - "), CE_TmVal(w, 1));
		p = CE_TM_NOPOWER(s_tmOn, s_tmType, w, CE_TmVal(w, 2)) ? CE_Str(CE_Pad(line, p, 18), "--")
			: CE_Str(CE_Dec(CE_Pad(line, p, 18), CE_TmVal(w, 2), 0), " W");
		CE_Line((uint8_t)(2 + w * 2), line, p);
	}
	CE_Line(7, line, CE_Str(line, ""));
	CE_TmMenu_Now();
}

/* leaving the overview: its row stops being redrawn */
static void CE_TmMenu_Leave(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);
	g_uiPeriodicFn = 0;
}

static void CE_TmMenu_Back(void)
{
	CE_TmMenu_Leave();
	WorkModeTiming_Back();                       /* back to Work Mode Set, on "Timing Mode" */
}

static void CE_TmMenu_UpDown(void)
{
	CE_ListStep();
	CE_TmMenu_Draw();
}

/* switch the work mode to Timing with the saved values; 1 = done */
static int CE_Tm_Activate(void)
{
	s_tmPendSet = 0;                         /* the saved windows count, not what a client wrote and never activated */
	if (g_storageMode == WORKMODE_TIMING)
	{
		/* already the work mode: apply the saved windows now, as Sofar's menu does (its Save always
		 * goes through WorkMode_Set -> StorageMode_SaveIfChanged -> EnergyMode_Run); else they waited
		 * for the energy manager's next run, once a minute (Task09_MinuteJobs) */
		EnergyMode_Run();
		return 1;
	}
	return WorkMode_Set(WORKMODE_TIMING) == 0;
}

static void CE_TmMenu_Ok(void)
{
	CE_TmMenu_Leave();
	s_tmWin = g_menuSel;
	CE_Tm_EditLoad();
	s_tmDigit = NO_DIGIT;
	g_menuSel = 0;
	CE_TmWin();
}

static void CE_TmMenu(void)
{
	uint8_t i;

	g_curScreen = CE_TmMenu;
	g_menuLast = CE_TM_WINS - 1;
	if (g_menuSel > CE_TM_WINS - 1)
		g_menuSel = 0;
	for (i = 0; i < CE_TM_WINS; i++)
	{
		g_menu[i].ok = CE_TmMenu_Ok;
		g_menu[i].back = CE_TmMenu_Back;
		g_menu[i].down = g_menu[i].up = CE_TmMenu_UpDown;
	}
	LCD_Clear();
	CE_TmMenu_Draw();
	g_uiPeriodicFn = CE_TmMenu_Now;              /* Task08, every second; the menu timeout (Screen_Home) clears it */
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);
}

/* Work Mode Set -> Timing Mode (src/app/menu_screens.c): selecting it switches the work mode to
 * Timing at once, with the saved windows. If they are not accepted (for example an overlap),
 * the reason is shown and the overview opens "not active"; saving a window activates it. */
void CE_TimingMenu_Open(void)
{
	const char *l1, *l2;
	char l3[PYL_COLS + 1];
	uint8_t field, win;

	g_menuSel = 0;
	s_tmWin = 0;
	if (CE_Tm_Activate())
	{
		CE_TmMenu();
		return;
	}
	CE_Tm_EditLoad();
	l3[0] = 0;
	if (!CE_Tm_Check(&l1, &l2, l3, &field, &win))
	{
		l1 = "The inverter refused";
		l2 = "the work mode.";
	}
	CE_Tm_Refused("Not activated:", l1, l2, l3, CE_Tm_ToOverview);
}

/* ---- Run Once: work mode 5 ----
 *
 * Charge or discharge at a set power for a set time, from Start on. At the end (the time is up,
 * the SOC limit is reached, or Stop) the inverter either goes back to the work mode it was in
 * before the run ("Then: Back to Auto", the default) or goes to standby and stays there until
 * another work mode is chosen ("Then: Standby"). Work Mode Set -> Run Once Mode opens the screen;
 * only Start makes it the work mode.
 * Like Timing (EnergyMode_2): Sofar's EnergyMode_0 runs first (force charge at a low SOC or
 * voltage, the 24-hour rule, the discharge depth), and the Community Edition's holds (cell
 * limits, Soft charge, Pause) act on the current limits as in every mode.
 * The run survives a restart (the daily one happens in Wait, which a hold or a full battery can
 * cause during a run): the end is saved as a time of the clock. After a start the saved run goes
 * on if the clock is between its start and its end, else it is over (also with a clock that
 * went back, or a clock chip that could not be read). Until that check (the first second of
 * Task09) the mode is standby (settings_loadall.c).
 * Back to the previous mode: that mode is saved as the work mode (EEPROM 0x3E, as a start loads it,
 * no checks: it was in use) and then the record; Passive starts in its standby. Once, at the end.
 * Only Task09 ends a run (CE_RunOnce_Step); Stop asks it to. A run left for another work mode is
 * over (stopped), and only Start can make Run Once the work mode (CE_RunOnce_Armed in WorkMode_Set):
 * Sofar's Passive timeout returns to the previous mode on some inverters. Start writes the record
 * before the work mode: a power cut in between leaves the previous mode and a run that is over.
 * Besides the clock (g_clockBcd, the soft clock: it ticks with Task09 and is set from the chip now and
 * then), a count of the run's seconds plus one minute ends it: a clock set back can lengthen a run
 * by one minute at most. (The count is not saved: after a restart it starts again from the saved end, so a
 * clock set back and then a restart in the same run lengthen it by as much as the clock was set back.)
 * EPS has precedence: while the inverter supplies the backup output, Run Once leaves the DSPs to
 * Sofar's rules (Auto), and Start is refused; the run's time goes on meanwhile.
 *   EEPROM CE_RO_ADDR (+0x4000), 16 bytes: 'C' 'E'  state  dir  power(2)  minutes(2)  soc
 *     end(4, seconds of Clock_ToTimeT)  previous mode  then  sum of bytes 0..14
 *   state: CE_RO_RUNNING, CE_RO_DONE (time), CE_RO_SOC (SOC limit), CE_RO_STOPPED; 0 = never ran.
 *   dir 0 charge, 1 discharge; soc 0 = no limit, else 5..100; then 0 standby, 1 back to the
 *   previous mode (0..4). Written at Start and at the end. */
#define CE_RO_ADDR     0x3EA0
#define CE_RO_RUNNING  1
#define CE_RO_DONE     2
#define CE_RO_SOC      3
#define CE_RO_STOPPED  4
#define CE_RO_MAX_MIN  1440

ME3K_AS_BUILT(uint32_t, CE_ClockNow, Clock_ToTimeT, (void));   /* defined returning time_t; see me3k/as_built.h */

static volatile uint8_t s_roState;
static uint8_t s_roDir, s_roSoc, s_roPrev, s_roThen = 1;
static uint16_t s_roPower = 500, s_roMin = 60;
static uint32_t s_roEnd;                     /* the end (running) or when it ended */
static volatile uint8_t s_roLoaded;          /* CE_Init has read the record */
static volatile uint8_t s_roChecked;         /* the saved run has been checked after the start */
static volatile uint8_t s_roStopReq;         /* Stop pressed: Task09 ends the run */
static volatile uint8_t s_roStarting;        /* Start under way: not "left for another mode" */
static uint8_t s_roArmed;                    /* WorkMode_Set(5) allowed once (Start) */
static uint32_t s_roLeftS;                   /* seconds the run may still take, besides the clock (+ 60 s) */
static uint8_t s_roEps;                      /* EPS as seen by the last CE_RunOnce_Step */
/* the screen */
static uint8_t s_roEdDir, s_roEdSoc, s_roEdPrev, s_roEdThen;
static uint16_t s_roEdPower, s_roEdMin;      /* minutes */
static uint8_t s_roDigit = NO_DIGIT, s_roDig[4], s_roShownRun;
static const char *s_roMsg;

static void CE_Ro_Save(void)
{
	uint8_t r[16] = { 'C', 'E' };
	uint8_t i, sum = 0;

	r[2] = s_roState;
	r[3] = s_roDir;
	r[4] = (uint8_t)(s_roPower >> 8);
	r[5] = (uint8_t)s_roPower;
	r[6] = (uint8_t)(s_roMin >> 8);
	r[7] = (uint8_t)s_roMin;
	r[8] = s_roSoc;
	r[9] = (uint8_t)(s_roEnd >> 24);
	r[10] = (uint8_t)(s_roEnd >> 16);
	r[11] = (uint8_t)(s_roEnd >> 8);
	r[12] = (uint8_t)s_roEnd;
	r[13] = s_roPrev;
	r[14] = s_roThen;
	for (i = 0; i < 15; i++)
		sum = (uint8_t)(sum + r[i]);
	r[15] = sum;
	CE_Rec_Save(r, CE_RO_ADDR, 16);
}

static void CE_RunOnce_Load(void)
{
	uint8_t r[16];
	uint8_t i, k, sum;
	uint16_t p, m;

	for (k = 0; k < 2; k++)
	{
		if (Eeprom_Read(r, CE_RO_ADDR + k * EE_MIRROR, 16) != 0 || r[0] != 'C' || r[1] != 'E')
			continue;
		for (i = 0, sum = 0; i < 15; i++)
			sum = (uint8_t)(sum + r[i]);
		p = (uint16_t)(r[4] << 8 | r[5]);
		m = (uint16_t)(r[6] << 8 | r[7]);
		if (sum != r[15] || r[2] > CE_RO_STOPPED || r[3] > 1 || p < 1 || p > CE_POWER_MAX_W || m < 1 || m > CE_RO_MAX_MIN
			|| (r[8] && (r[8] < 5 || r[8] > 100)) || r[13] > WORKMODE_PEAK_SHAVING || r[14] > 1)
			continue;
		s_roState = r[2];
		s_roDir = r[3];
		s_roPower = p;
		s_roMin = m;
		s_roSoc = r[8];
		s_roEnd = (uint32_t)r[9] << 24 | (uint32_t)r[10] << 16 | (uint32_t)r[11] << 8 | r[12];
		s_roPrev = r[13];
		s_roThen = r[14];
		break;
	}
	if (k == 2)
		s_roState = 0;                       /* no record, or a bad one: nothing runs */
	s_roLoaded = 1;
}

static int CE_Ro_Running(void)
{
	return g_storageMode == WORKMODE_RUN_ONCE && s_roChecked && s_roState == CE_RO_RUNNING;
}

/* WorkMode_Set(5) (src/app/workmode_set.c): 1 = Start asked for it (once) */
int CE_RunOnce_Armed(void)
{
	uint8_t a = s_roArmed;

	s_roArmed = 0;
	return a;
}

/* EnergyMode_Run with work mode 5 */
void CE_RunOnce_Energy(void)
{
	if (EnergyMode_0() != 0)
		return;
	if (CE_InEps())
	{
		g_dspCmdMode = DSPCMD_AUTO;              /* EPS first: as in Auto, run or not */
		g_dspChargePowerW = g_dspDischargePowerW = 0;
	}
	else if (CE_Ro_Running())
	{
		g_dspCmdMode = s_roDir ? DSPCMD_DISCHARGE : DSPCMD_CHARGE;
		g_dspChargePowerW = s_roDir ? 0 : s_roPower;
		g_dspDischargePowerW = s_roDir ? s_roPower : 0;
	}
	else
	{
		g_dspCmdMode = DSPCMD_STANDBY;
		g_dspChargePowerW = g_dspDischargePowerW = 0;
	}
}

/* the SOC limit is reached (only once the battery's values are in: in the first 2 minutes after a
 * start a limit already reached is not refused at Start; the run then ends at its first check) */
static int CE_Ro_SocReached(uint8_t dir, uint8_t soc)
{
	if (!soc || !CE_PylValuesIn())
		return 0;
	uint16_t now = g_invStatusNow.soc;           /* as the home screen: one fresh read */

	return dir ? now <= soc : now >= soc;
}

/* the end of a run (Task09 only): the work mode first, then the record */
static void CE_Ro_End(uint8_t state, uint32_t now)
{
	s_roState = state;
	if (now < s_roEnd)
		s_roEnd = now;
	if (s_roThen && s_roPrev <= WORKMODE_PEAK_SHAVING)
	{
		uint8_t mine;

		OS_ENTER_CRITICAL();                     /* a work mode set meanwhile (Modbus 0x1200, Task08) wins */
		mine = g_storageMode == WORKMODE_RUN_ONCE;
		if (mine)
			g_storageMode = s_roPrev;
		OS_EXIT_CRITICAL();
		if (!mine)
			s_roState = CE_RO_STOPPED;
		else if (s_roPrev == WORKMODE_PASSIVE)
		{
			g_passive.mode = PASSIVE_MODE_STANDBY;   /* until the remote side commands */
			g_passive.powerW = 0;
		}
		StorageMode_SaveIfChanged();             /* EEPROM 0x3E, then EnergyMode_Run */
		CE_Ro_Save();
	}
	else
	{
		CE_Ro_Save();
		EnergyMode_Run();                        /* standby now, not at the next minute */
	}
}

/* Task09, once a second */
void CE_RunOnce_Step(void)
{
	uint32_t now;
	uint8_t first = !s_roChecked, eps = (uint8_t)CE_InEps();   /* EPS read once */

	if (!s_roLoaded)                             /* Task09 may run before CE_Init */
		return;
	if (s_roState == CE_RO_RUNNING && g_storageMode != WORKMODE_RUN_ONCE && !s_roStarting)
	{
		s_roState = CE_RO_STOPPED;               /* left for another work mode: the run is over */
		s_roChecked = 1;
		CE_Ro_Save();
		return;
	}
	if (g_storageMode == WORKMODE_RUN_ONCE && s_roState == CE_RO_RUNNING && !s_roStarting)
	{
		s_roChecked = 1;
		now = CE_ClockNow();
		if (first)                               /* after a start: the count from the saved end */
			s_roLeftS = (now < s_roEnd ? s_roEnd - now : 0) + 60;
		if (s_roLeftS)
			s_roLeftS--;
		if (s_roStopReq)
		{
			s_roStopReq = 0;                     /* cleared only here, where it is served */
			CE_Ro_End(CE_RO_STOPPED, now);
		}
		else if (now >= s_roEnd || now + (uint32_t)s_roMin * 60 < s_roEnd || !s_roLeftS)
			CE_Ro_End(CE_RO_DONE, now);          /* the time is up, or the clock is before the start / set back */
		else if (CE_Ro_SocReached(s_roDir, s_roSoc))
			CE_Ro_End(CE_RO_SOC, now);
		else if (first || s_roEps != eps)
			EnergyMode_Run();                    /* the saved run goes on after a start; EPS began or ended */
		s_roEps = eps;
		return;
	}
	if (s_roState != CE_RO_RUNNING)
		s_roStopReq = 0;                         /* nothing to stop */
	s_roChecked = 1;
	if (g_storageMode == WORKMODE_RUN_ONCE && (first || s_roEps != eps))
		EnergyMode_Run();                        /* standby (settings_loadall.c set it at the start); EPS began or ended */
	s_roEps = eps;
}

/* Sofar's names of the work modes (5 rows) and "Run Once Mode" */
const char *CE_WorkModeName(uint8_t m)
{
	return m <= WORKMODE_PEAK_SHAVING ? g_txtWorkMode[m][g_language] : m == WORKMODE_RUN_ONCE ? "Run Once Mode" : "";
}

/* short names for "Then: Back to ..." (English, as the rest of the Community Edition's screens) */
static const char *CE_Ro_ModeShort(uint8_t m)
{
	static const char *const n[5] = { "Auto", "Time-of-use", "Timing", "Passive", "Peak Shaving" };

	return m <= WORKMODE_PEAK_SHAVING ? n[m] : "?";
}

/* the home screen's reason while Run Once is in standby */
static const char *CE_RunOnce_Reason(void)
{
	if (!s_roChecked)
		return "Run Once: starting";
	switch (s_roState)
	{
	case CE_RO_RUNNING: return "Run Once: starting";       /* until the next energy manager run */
	case CE_RO_SOC:     return "Run Once: SOC limit";
	case CE_RO_STOPPED: return "Run Once: stopped";
	case CE_RO_DONE:    return "Run Once: done";
	default:            return "Run Once: not run";
	}
}

/* home screen row 1, lowest priority (CE_Home_DrawProt): "Run Once: 0:41 left" while a run is on,
 * the minutes rounded up as on the Run Once screen; 1 = shown (line may be 0: only the question) */
static int CE_RunOnce_HomeText(char *line)
{
	uint32_t now, m;
	char *p;

	if (!CE_Ro_Running())
		return 0;
	if (line)
	{
		now = CE_ClockNow();
		m = now < s_roEnd ? (s_roEnd - now + 59) / 60 : 0;
		p = CE_Dec(CE_Str(line, "Run Once: "), (int32_t)(m / 60), 0);
		*p++ = ':';
		*p++ = (char)('0' + m % 60 / 10);
		*p++ = (char)('0' + m % 10);
		*CE_Str(p, " left") = 0;
	}
	return 1;
}

/* hh:mm of a time of Clock_ToTimeT (seconds since 1970 of the local clock) */
static char *CE_Ro_Hm(char *p, uint32_t t)
{
	uint32_t s = t % 86400;

	return CE_Tm_Time(p, (uint16_t)(CE_Bcd((uint8_t)(s / 3600)) << 8 | CE_Bcd((uint8_t)(s / 60 % 60))));
}

/* ---- what the Community Edition does by itself, on the SD card ----
 *
 * CE_MODIFIED (added). "Why did the battery stop last night": lines in the event log of the day when a cell
 * limit, a rest of Soft charge, Run Once or Pause Battery Current begins and ends, when the RS485 bus guard
 * had to act, and at the start. Only while "SD Card Event Log" is on, unlike the two writers above, whose
 * lines are about faults.
 * Read only: once a round in Task09 the states are compared with the ones of the round before; the code
 * that acts knows nothing of it.
 *   since, hour, min  when it began
 *   key               the state while it is on, 0 = off; another value than before is an end and a new beginning
 *   limit             cell limit in force when it began (a block ends at once when the limit is edited)
 *   end...            of the last one whose beginning is on the card
 * A beginning that has not been written when the action ends is dropped, its end too. An end is written
 * before any beginning. The texts have no comma: the readings follow in columns of their own.
 * A line that the writer drops (the card has just gone) counts as written. */
enum { ACT_CHG, ACT_DIS, ACT_REST, ACT_RO, ACT_PAUSE, ACT_TEMP, ACT_N };
#define ACT_PER_HOUR 10                      /* beginnings an hour; the ends belong to them */

static struct
{
	uint32_t since, key, endTick, endSecs;   /* endSecs 0: not known, it was on before the start */
	uint16_t limit, endVal;
	uint8_t hour, min, endHour, endMin;
	const char *endWhy;                      /* 0 = the normal end */
} s_act[ACT_N];
static uint8_t s_actNew;                     /* bit n: the beginning is to be written */
static uint8_t s_actLogged;                  /* ... is on the card, the action is still on */
static uint8_t s_actEnd;                     /* ... the end is to be written */

/* " after 34 min", and when the line is written late (the card was out) also " (14:05)" */
static char *CE_Act_After(char *p, uint8_t i)
{
	uint32_t secs = s_act[i].endSecs;

	if (secs)
	{
		p = CE_Str(p, " after ");
		if (secs < 120)
			p = CE_Str(CE_Dec(p, (int32_t)secs, 0), " s");
		else if (secs < 120 * 60)
			p = CE_Str(CE_Dec(p, (int32_t)(secs / 60), 0), " min");
		else
			p = CE_Str(CE_Dec(p, (int32_t)(secs / 3600), 0), " h");
	}
	if (OSTime - s_act[i].endTick > 15UL * OS_TICKS_PER_SEC)
	{
		p = CE_Bcd2(CE_Str(p, " (at "), s_act[i].endHour);
		p = CE_Str(CE_Bcd2(CE_Str(p, ":"), s_act[i].endMin), ")");
	}
	return p;
}

/* the states now; 0 = the action is not on */
static uint32_t CE_Act_Key(uint8_t i)
{
	uint8_t why;

	switch (i)
	{
	case ACT_CHG:
		return s_protChgBlock;
	case ACT_DIS:
		return (uint32_t)CE_DisBlockedByCell();      /* in EPS the block is there but does not act */
	case ACT_REST:
		/* a rest that came with the cell limit: told when the limit is over and the rest goes on */
		why = CE_Soft_Reason();
		return why == CE_SOFTREST_MAXCELL && s_protChgBlock && !s_act[ACT_REST].key ? 0 : why;
	case ACT_RO:
		return CE_Ro_Running() && !s_roStarting ? s_roEnd : 0;
	case ACT_TEMP:
		return s_tempChg != 0;               /* also while it gives way: the hold is there */
	default:
		return s_pauseOn;
	}
}

static void CE_Act_Ended(uint8_t i, uint32_t now, int stale)
{
	uint8_t b[8];
	const char *why = 0;
	uint16_t v = 0;

	if (i == ACT_CHG || i == ACT_DIS)
	{
		if (i == ACT_DIS && s_protDisBlock)
			why = "EPS";
		else if (!s_protOn || g_bms.type != BATTYPE_PYLON)
			why = "switched off";
		else if (stale)
			why = "no cell data";
		else if (s_act[i].limit != (i == ACT_CHG ? s_protMax : s_protMin))
			why = "limit changed";
		else
		{
			CE_Pyl_Get(PF_373, b);
			v = i == ACT_CHG ? U16(b, 2) : U16(b, 0);
			/* a reading that cannot be cells came after the one that ended the block (CE_Prot_OnCells) */
			if (!CE_CELLS_OK(U16(b, 0), U16(b, 2)))
				why = "no cell data";
			/* not where CE_Prot_OnCells ends a block: the same limit saved again, or the data was gone for a moment */
			else if (i == ACT_CHG ? v + PROT_RELEASE_MV > s_protMax : v < s_protMin + PROT_RELEASE_MV)
				why = "starts again";
		}
	}
	else if (i == ACT_REST)
	{
		if (!CE_Soft_Active())
			why = "switched off";
		else if (CE_Pyl_Get(PF_355, b))
			v = U16(b, 0);
	}
	else if (i == ACT_RO)
		why = s_roState == CE_RO_DONE ? "time" : s_roState == CE_RO_SOC ? "SOC limit" : "stopped";
	else if (i == ACT_TEMP)
	{
		if (!s_tempOn || g_bms.type != BATTYPE_PYLON)
			why = "switched off";
		else if (!s_tempSeen || (int32_t)(now - s_tempTick) > (int32_t)PYL_STALE)   /* a newer frame: not stale */
			why = "no cell data";
		else if (s_act[i].limit != (uint16_t)(s_tempMax << 8 | s_tempMin))
			why = "limit changed";
		else
			v = (uint16_t)(s_tempTripCold ? s_tempLo : s_tempHi);
	}
	s_act[i].endWhy = why;
	s_act[i].endVal = v;
	s_act[i].endSecs = s_act[i].since < 20UL * OS_TICKS_PER_SEC ? 0 : (now - s_act[i].since) / OS_TICKS_PER_SEC;
	s_act[i].endTick = now;
	s_act[i].endHour = g_clockBcd.hour;
	s_act[i].endMin = g_clockBcd.min;
}

static char *CE_Act_EndText(char *p, uint8_t i)
{
	const char *why = s_act[i].endWhy;

	switch (i)
	{
	case ACT_CHG:
	case ACT_DIS:
		p = CE_Str(CE_Str(p, "CE cell limit: "), i == ACT_CHG ? "charging" : "discharging");
		p = CE_Act_After(CE_Str(p, why ? " block ended" : " allowed again"), i);
		if (!why)
			return CE_Str(CE_Dec(CE_Str(p, " at cell "), s_act[i].endVal, 3), "V");
		break;
	case ACT_REST:
		p = CE_Act_After(CE_Str(p, "CE Soft charge: rest over"), i);
		if (!why)
			return CE_Dec(CE_Str(p, " at SOC "), s_act[i].endVal, 0);
		break;
	case ACT_RO:
		p = CE_Act_After(CE_Str(p, "CE Run Once: ended"), i);
		break;
	case ACT_TEMP:
		p = CE_Act_After(CE_Str(p, why ? "CE cell temp: charging hold ended" : "CE cell temp: charging allowed again"), i);
		if (!why)
			return CE_Str(CE_Dec(CE_Str(p, " at "), (int16_t)s_act[i].endVal, 0), "C");
		break;
	default:
		return CE_Act_After(CE_Str(p, "CE battery current normal again"), i);
	}
	return CE_Str(CE_Str(CE_Str(p, " ("), why), ")");
}

static char *CE_Act_BeginText(char *p, uint8_t i, uint32_t now)
{
	uint8_t b[8], late = 1;

	p = CE_Str(p, i == ACT_CHG ? "CE cell limit: charging off" : i == ACT_DIS ? "CE cell limit: discharging off"
		: i == ACT_REST ? "CE Soft charge: rest" : i == ACT_RO ? "CE Run Once:"
		: i == ACT_TEMP ? "CE cell temp: charging off" : "CE battery current paused");
	if (s_act[i].since < 20UL * OS_TICKS_PER_SEC)    /* it was on before the restart, or may have been */
		p = CE_Str(p, " (at start)");
	else if (now - s_act[i].since > 15UL * OS_TICKS_PER_SEC)
	{
		p = CE_Bcd2(CE_Str(p, " (since "), s_act[i].hour);
		p = CE_Str(CE_Bcd2(CE_Str(p, ":"), s_act[i].min), ")");
	}
	else
		late = 0;
	if (i == ACT_CHG || i == ACT_DIS)
	{
		p = CE_Dec(CE_Str(p, " at cell "), i == ACT_CHG ? s_protChgTripMv : s_protDisTripMv, 3);
		p = CE_Str(CE_Dec(CE_Str(p, "V (limit "), s_act[i].limit, 3), "V)");
	}
	else if (i == ACT_REST)
	{
		p = CE_Str(CE_Str(CE_Str(p, " ("), CE_Soft_ReasonText((uint8_t)s_act[i].key)), ")");
		if (!late && CE_Cells_Get(b, 0))
		{
			p = CE_Dec(CE_Str(p, " cells "), U16(b, 0), 3);
			p = CE_Str(CE_Dec(CE_Str(p, " "), U16(b, 2), 3), "V");
		}
	}
	else if (i == ACT_TEMP)
	{
		p = CE_Dec(CE_Str(p, " at "), s_tempTripC, 0);
		p = CE_Str(p, s_tempTripCold ? "C (min " : "C (max ");
		p = CE_Str(CE_Dec(p, s_tempTripCold ? s_tempMin : s_tempMax, 0), "C)");
	}
	else if (i == ACT_RO)
	{
		p = CE_Dec(CE_Str(p, s_roDir ? " discharge " : " charge "), s_roPower, 0);
		p = CE_Ro_Hm(CE_Str(p, "W until "), s_act[i].key);
	}
	return p;
}

/* wrote = another line went to the card in this round */
static void CE_Act_Step(int wrote)
{
	static uint32_t hourTick, guardTick;
	static uint16_t guardLogged;
	static uint8_t count, full, started;
	uint32_t tick = s_protCellTick;          /* before OSTime: a reading arriving meanwhile cannot wrap the age */
	uint32_t now = OSTime, key;
	uint16_t guard = CE_Rs485_GuardCount();
	char *p = s_ceLine;
	uint8_t i, m;

	for (i = 0; i < ACT_N; i++)
	{
		m = (uint8_t)(1 << i);
		key = CE_Act_Key(i);
		if (key == s_act[i].key)
			continue;
		if (s_actLogged & m)
		{
			CE_Act_Ended(i, now, now - tick > PYL_STALE);
			s_actEnd |= m;
		}
		s_actLogged &= (uint8_t)~m;
		s_actNew &= (uint8_t)~m;
		s_act[i].key = key;
		if (key)
		{
			s_act[i].since = now;
			s_act[i].hour = g_clockBcd.hour;
			s_act[i].min = g_clockBcd.min;
			s_act[i].limit = i == ACT_CHG ? s_protMax : i == ACT_DIS ? s_protMin   /* only these three have one */
				: i == ACT_TEMP ? (uint16_t)(s_tempMax << 8 | s_tempMin) : 0;
			s_actNew |= m;
		}
	}
	if (!s_evLogOn)
	{
		/* nothing is kept for later but what is still on: that gets its line when the log is switched on */
		s_actNew |= s_actLogged;
		s_actLogged = s_actEnd = 0;
		guardLogged = guard;
		if (now >= 60UL * OS_TICKS_PER_SEC)
			started = 1;
		return;
	}
	if (wrote || now < 60UL * OS_TICKS_PER_SEC || CE_EvLog_NoCard())   /* not in the first minute, see CE_Soft_Log */
		return;
	if (now - hourTick >= 3600UL * OS_TICKS_PER_SEC)
	{
		hourTick = now;
		count = full = 0;
	}
	if (!started)
	{
		started = 1;
		if (now < 300UL * OS_TICKS_PER_SEC)  /* else the card came later */
			p = CE_Rr_LogText(CE_Str(p, "CE log: inverter started"));
	}
	if (p != s_ceLine)
		;
	else if (s_actEnd)
	{
		for (i = 0; !(s_actEnd >> i & 1); i++)
			;
		s_actEnd &= (uint8_t)~(1 << i);
		p = CE_Act_EndText(p, i);
	}
	else if (guard != guardLogged && (!guardTick || now - guardTick >= 3600UL * OS_TICKS_PER_SEC))
	{
		/* its own limit, one an hour: it must not use up the others */
		guardTick = now;
		guardLogged = guard;
		p = CE_Dec(CE_Str(p, "CE RS485 bus guard acted "), guard, 0);
		p = CE_Str(p, guard == 1 ? " time since the start" : " times since the start");
	}
	else if (s_actNew && count < ACT_PER_HOUR)
	{
		for (i = 0; !(s_actNew >> i & 1); i++)
			;
		s_actNew &= (uint8_t)~(1 << i);
		s_actLogged |= (uint8_t)(1 << i);
		count++;
		p = CE_Act_BeginText(p, i, now);
	}
	else if (s_actNew && !full)
	{
		full = 1;
		p = CE_Str(p, "CE log: more not logged for now");
	}
	if (p != s_ceLine)
		EventCsv_Add((const uint8_t *)s_ceLine, (uint8_t)(p - s_ceLine));
}

static char *CE_Ro_Dur(char *p, uint16_t m)   /* hh:mm, as the editor shows it */
{
	*p++ = (char)('0' + m / 600);
	*p++ = (char)('0' + m / 60 % 10);
	*p++ = ':';
	*p++ = (char)('0' + m % 60 / 10);
	*p++ = (char)('0' + m % 10);
	return p;
}

/* a line: the label on the left, the value right-justified (ending at the last column); returns
 * the value's first column */
static uint8_t CE_Ro_Row(uint8_t row, const char *label, const char *val, uint8_t sel)
{
	char line[2 * PYL_COLS + 1];
	char *p = CE_Str(line, label);
	uint8_t n = 0;

	while (val[n] && n < PYL_COLS)
		n++;
	p = CE_StrW(p, val, (uint8_t)(PYL_COLS - (p - line)));
	if (p > line + PYL_COLS)                     /* too long (not with the texts used): cut */
		p = line + PYL_COLS;
	*p = 0;
	LCD_DrawText(0, row, line, sel);
	return (uint8_t)(PYL_COLS - n);
}

static char *CE_Ro_Then(char *p, uint8_t then, uint8_t prev)
{
	return then ? CE_Str(CE_Str(p, "Back to "), CE_Ro_ModeShort(prev)) : CE_Str(p, "Standby");
}

/* ---- the screen: set up (Direction, Power, Time, Stop at SOC, Then, Start) or running (Stop) ---- */

static void CE_RoMenu(void);

enum { ROLINE_DIRECTION, ROLINE_POWER, ROLINE_TIME, ROLINE_SOC, ROLINE_THEN, ROLINE_START };

/* field f (ROLINE_POWER, _TIME, _SOC), digit i: the largest value */
static uint8_t CE_Ro_DigitMax(uint8_t f, uint8_t i)
{
	if (f == ROLINE_POWER)                       /* power 0000..3000 */
		return i == 0 ? 3 : (s_roDig[0] >= 3 ? 0 : 9);
	if (f == ROLINE_TIME)                        /* time hh:mm, up to 24:00 */
		switch (i)
		{
		case 0: return 2;
		case 1: return s_roDig[0] >= 2 ? 4 : 9;
		case 2: return s_roDig[0] >= 2 && s_roDig[1] >= 4 ? 0 : 5;
		default: return s_roDig[0] >= 2 && s_roDig[1] >= 4 ? 0 : 9;
		}
	return i == 0 ? 1 : (s_roDig[0] >= 1 ? 0 : 9);   /* SOC 000..100 */
}

static uint8_t CE_Ro_Digits(uint8_t f)
{
	return f == ROLINE_SOC ? 3 : 4;
}

static void CE_Ro_DrawRunning(void)
{
	char v[PYL_COLS + 1], line[48];              /* line: also s_reasonLine (40), cut by CE_Line */
	char *p;
	int32_t w;
	uint32_t now = CE_ClockNow();

	*CE_Str(CE_Dec(v, s_roPower, 0), " W") = 0;
	CE_Ro_Row(1, s_roDir ? "Discharge" : "Charge", v, 0);
	*(s_roSoc ? CE_Str(CE_Dec(v, s_roSoc, 0), " %") : CE_Str(v, "none")) = 0;
	CE_Ro_Row(2, "Stop at SOC", v, 0);
	p = CE_Ro_Hm(v, s_roEnd);
	*CE_Str(CE_Dec(CE_Str(p, " ("), now < s_roEnd ? (int32_t)((s_roEnd - now + 59) / 60) : 0, 0), " min)") = 0;
	CE_Ro_Row(3, "Ends", v, 0);
	*CE_Ro_Then(v, s_roThen, s_roPrev) = 0;
	CE_Ro_Row(4, "Then", v, 0);
	*(s_roThen ? CE_Str(CE_Str(v, "back to "), CE_Ro_ModeShort(s_roPrev)) : CE_Str(v, "standby")) = 0;
	CE_Ro_Row(5, "Stop", v, 1);
	w = (int32_t)g_invStatus.battV * g_invStatus.battI / 1000;   /* 0.1 V * 0.01 A */
	if (w > 0)
		*CE_Str(CE_Dec(CE_Str(v, "charging "), w, 0), " W") = 0;
	else if (w < 0)
		*CE_Str(CE_Dec(CE_Str(v, "discharging "), -w, 0), " W") = 0;
	else
		*CE_Str(v, "no current") = 0;
	CE_Ro_Row(6, "Battery", v, 0);
	/* no current: why, as the home screen says it (the Community Edition's hold, else the reason
	 * for the standby: the battery's limits, force charge, "Ready, inverter waiting" ...) */
	p = CE_Str(line, "");
	if (CE_InEps())
		p = CE_Str(line, "EPS first: Run Once waits");
	else if (w == 0)
	{
		char b = CE_BlockNow(0);

		if (b)
			p = CE_Str(line, b == 'P' ? "Held: Pause Battery" : b == 'H' ? "Held: high cell"
			           : b == 'R' ? "Held: full (Soft charge)" : b == 'C' ? "Held: cold cell" : b == 'T' ? "Held: hot cell"
			           : "Held: low cell");
		else
		{
			CE_Reason_Update(CE_AnyBlock());
			if (s_reason)
				p = CE_Str(line, s_reasonLine);
		}
	}
	CE_Line(7, line, p);
	CE_Line(8, line, CE_Str(line, s_roStopReq ? "Stopping..." : "OK: stop   Back: return"));   /* until Task09 has ended it */
}

static void CE_Ro_Draw(void)
{
	static const char *const label[5] = { "Direction", "Power", "Time", "Stop at SOC", "Then" };
	char line[2 * PYL_COLS + 1], v[PYL_COLS + 1];
	char *p;
	uint8_t f, i, c, run = CE_Ro_Running(), active = g_storageMode == WORKMODE_RUN_ONCE;

	p = CE_Str(line, "Run Once Mode");
	p = CE_StrW(p, !active ? "(not active)" : run ? "(running)" : "(standby)", (uint8_t)(PYL_COLS - (p - line)));
	*p = 0;
	LCD_DrawText(0, 0, line, 0);
	if (s_roShownRun != run)
	{
		/* the run ended (Task09): the other layout with its keys; the screen refresh (Task08) and
		 * the keys (Task06) both hold g_mtx1, so this cannot cut into a key's handler */
		CE_RoMenu();
		return;
	}
	if (run)
	{
		CE_Ro_DrawRunning();
		return;
	}
	for (f = 0; f < 5; f++)
	{
		if (s_roDigit != NO_DIGIT && f == g_menuSel)
		{
			for (i = 0, p = v; i < CE_Ro_Digits(f); i++)   /* the digits being edited */
			{
				if (f == ROLINE_TIME && i == 2)
					*p++ = ':';
				*p++ = (char)('0' + s_roDig[i]);
			}
			*CE_Str(p, f == ROLINE_POWER ? " W" : f == ROLINE_SOC ? " %" : "") = 0;
		}
		else if (f == ROLINE_DIRECTION)
			*CE_Str(v, s_roEdDir ? "Discharge" : "Charge") = 0;
		else if (f == ROLINE_POWER)
			*CE_Str(CE_Dec(v, s_roEdPower, 0), " W") = 0;
		else if (f == ROLINE_TIME)
			*CE_Ro_Dur(v, s_roEdMin) = 0;
		else if (f == ROLINE_SOC)
			*(s_roEdSoc ? CE_Str(CE_Dec(v, s_roEdSoc, 0), " %") : CE_Str(v, "none")) = 0;
		else
			*CE_Ro_Then(v, s_roEdThen, s_roEdPrev) = 0;
		c = CE_Ro_Row((uint8_t)(1 + f), label[f], v, s_roDigit == NO_DIGIT && f == g_menuSel);
		if (s_roDigit != NO_DIGIT && f == g_menuSel)
		{
			char d[2] = { (char)('0' + s_roDig[s_roDigit]), 0 };

			LCD_DrawText((uint8_t)(c + s_roDigit + (f == ROLINE_TIME && s_roDigit >= 2)), (uint8_t)(1 + f), d, 1);
		}
	}
	p = CE_Pad(line, CE_Str(line, "Start"), PYL_COLS);
	*p = 0;
	LCD_DrawText(0, 6, line, s_roDigit == NO_DIGIT && g_menuSel == ROLINE_START);
	if (s_roDigit != NO_DIGIT)
	{
		CE_Line(7, line, CE_Str(line, "Up, Down: digit  OK: next"));
		CE_Line(8, line, CE_Str(line, "Back: previous digit"));
		return;
	}
	if (s_roMsg)
		p = CE_Str(line, s_roMsg);
	else if (s_roState >= CE_RO_DONE && s_roState <= CE_RO_STOPPED)
	{
		p = CE_Ro_Hm(CE_Str(line, s_roState == CE_RO_STOPPED ? "Last: stopped " : "Last: done "), s_roEnd);
		p = CE_Str(p, s_roState == CE_RO_SOC ? " (SOC)" : s_roState == CE_RO_DONE ? " (time)" : "");
	}
	else
		p = CE_Str(line, "");
	CE_Line(7, line, p);
	CE_Line(8, line, CE_Str(line, "OK: change   Back: return"));
}

/* the layout no longer fits the run (it ended): the keys of the other one first */
static int CE_Ro_Stale(void)
{
	if (s_roShownRun == CE_Ro_Running())
		return 0;
	CE_RoMenu();
	return 1;
}

static void CE_Ro_UpDown(void)
{
	uint8_t f = g_menuSel, mx, i;

	if (CE_Ro_Stale())
		return;
	s_roMsg = 0;
	if (s_roDigit == NO_DIGIT)
	{
		CE_ListStep();
		CE_Ro_Draw();
		return;
	}
	mx = CE_Ro_DigitMax(f, s_roDigit);
	if (g_key == KEY_UP)
		s_roDig[s_roDigit] = s_roDig[s_roDigit] >= mx ? 0 : s_roDig[s_roDigit] + 1;
	else if (g_key == KEY_DOWN)
		s_roDig[s_roDigit] = s_roDig[s_roDigit] == 0 || s_roDig[s_roDigit] > mx ? mx : s_roDig[s_roDigit] - 1;
	for (i = s_roDigit + 1; i < CE_Ro_Digits(f); i++)   /* a later digit beyond its new range: down to it */
		if (s_roDig[i] > CE_Ro_DigitMax(f, i))
			s_roDig[i] = CE_Ro_DigitMax(f, i);
	CE_Ro_Draw();
}

/* Start: the checks, then the run; a refusal is shown on line 7 */
static void CE_Ro_Start(void)
{
	static char msg[2 * PYL_COLS];
	uint16_t depth = CE_Depth_OnGrid();

	if (CE_InEps())
		s_roMsg = "Not during EPS (backup)";
	else if (s_roEdPower < 1)
		s_roMsg = "Power: 1 .. 3000 W";
	else if (s_roEdMin < 1 || s_roEdMin > CE_RO_MAX_MIN)
		s_roMsg = "Time: 0:01 .. 24:00";
	else if (s_roEdSoc && s_roEdSoc < 5)
		s_roMsg = "Stop at SOC: 5 .. 100 %";
	else if (CE_Ro_SocReached(s_roEdDir, s_roEdSoc))
	{
		*CE_Str(CE_Dec(CE_Str(msg, "SOC is already "), g_invStatusNow.soc, 0), " %") = 0;
		s_roMsg = msg;
	}
	else if (s_roEdDir && s_roEdSoc && depth <= 100 && s_roEdSoc < 100 - depth)
	{
		*CE_Str(CE_Dec(CE_Str(msg, "Discharge Depth: min "), 100 - depth, 0), "%") = 0;
		s_roMsg = msg;
	}
	if (s_roMsg)
	{
		CE_Ro_Draw();
		return;
	}
	s_roStarting = 1;                            /* Task09 leaves the run alone until it is set up */
	s_roDir = s_roEdDir;
	s_roPower = s_roEdPower;
	s_roMin = s_roEdMin;
	s_roSoc = s_roEdSoc;
	s_roThen = s_roEdThen;
	s_roPrev = s_roEdPrev;                       /* the mode "Then" shows */
	s_roEnd = CE_ClockNow() + (uint32_t)s_roMin * 60;
	s_roLeftS = (uint32_t)s_roMin * 60 + 60;
	s_roState = CE_RO_RUNNING;
	s_roChecked = 1;
	s_roStopReq = 0;
	s_roEps = 0;
	CE_Ro_Save();                                /* the record first, then the work mode */
	s_roArmed = 1;
	if (WorkMode_Set(WORKMODE_RUN_ONCE) != 0)
	{
		s_roArmed = 0;
		s_roState = CE_RO_STOPPED;               /* refused: no run */
		CE_Ro_Save();
		s_roStarting = 0;
		s_roMsg = "The inverter refused it.";
		CE_RoMenu();
		return;
	}
	s_roStarting = 0;
	CE_RoMenu();
}

/* Stop: Task09 ends the run within a second; the screen follows by itself (CE_Ro_Draw) */
static void CE_Ro_Stop(void)
{
	char line[PYL_COLS + 1];

	s_roStopReq = 1;
	CE_Line(8, line, CE_Str(line, "Stopping..."));
}

static void CE_Ro_Ok(void)
{
	uint8_t f = g_menuSel, i;
	uint16_t v;

	if (CE_Ro_Stale())
		return;
	s_roMsg = 0;
	if (s_roShownRun)
	{
		CE_Ro_Stop();
		return;
	}
	if (s_roDigit == NO_DIGIT)
	{
		if (f == ROLINE_START)
		{
			CE_Ro_Start();
			return;
		}
		if (f == ROLINE_DIRECTION)
			s_roEdDir ^= 1;
		else if (f == ROLINE_THEN)
			s_roEdThen ^= 1;
		else
		{
			v = f == ROLINE_POWER ? s_roEdPower : f == ROLINE_TIME ? (uint16_t)(s_roEdMin / 60 * 100 + s_roEdMin % 60) : s_roEdSoc;
			if (f == ROLINE_SOC)
			{
				s_roDig[0] = (uint8_t)(v / 100);
				s_roDig[1] = (uint8_t)(v / 10 % 10);
				s_roDig[2] = (uint8_t)(v % 10);
			}
			else
			{
				s_roDig[0] = (uint8_t)(v / 1000);
				s_roDig[1] = (uint8_t)(v / 100 % 10);
				s_roDig[2] = (uint8_t)(v / 10 % 10);
				s_roDig[3] = (uint8_t)(v % 10);
			}
			for (i = 0; i < CE_Ro_Digits(f); i++)   /* a value out of range */
				if (s_roDig[i] > CE_Ro_DigitMax(f, i))
					s_roDig[i] = CE_Ro_DigitMax(f, i);
			s_roDigit = 0;
		}
	}
	else if (s_roDigit + 1 < CE_Ro_Digits(f))
		s_roDigit++;
	else
	{
		if (f == ROLINE_POWER)
			s_roEdPower = (uint16_t)(s_roDig[0] * 1000 + s_roDig[1] * 100 + s_roDig[2] * 10 + s_roDig[3]);
		else if (f == ROLINE_TIME)
			s_roEdMin = (uint16_t)((s_roDig[0] * 10 + s_roDig[1]) * 60 + s_roDig[2] * 10 + s_roDig[3]);
		else
			s_roEdSoc = (uint8_t)(s_roDig[0] * 100 + s_roDig[1] * 10 + s_roDig[2]);
		s_roDigit = NO_DIGIT;
	}
	CE_Ro_Draw();
}

static void CE_Ro_Back(void)
{
	if (CE_Ro_Stale())
		return;
	s_roMsg = 0;
	if (s_roDigit != NO_DIGIT)
	{
		if (s_roDigit == 0)
			s_roDigit = NO_DIGIT;                /* cancel: the value stays as it was */
		else
			s_roDigit--;
		CE_Ro_Draw();
		return;
	}
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);
	g_uiPeriodicFn = 0;
	Menu_WorkMode();                             /* back to Work Mode Set (the cursor on the mode in use) ... */
	g_menuSel = WORKMODE_RUN_ONCE;               /* ... then on "Run Once Mode" */
	WorkModeMenu_UpDown();                       /* Back is no Up / Down: only redraws */
}

/* the keys of the layout that fits (set up or running), then draw; from a key (Task06), or from the
 * refresh when a run has ended (Task08, CE_Ro_Draw); both hold g_mtx1 */
static void CE_RoMenu(void)
{
	uint8_t i;

	s_roShownRun = (uint8_t)CE_Ro_Running();
	s_roDigit = NO_DIGIT;
	g_curScreen = CE_RoMenu;
	g_menuLast = s_roShownRun ? 0 : ROLINE_START;   /* Stop, or Direction, Power, Time, Stop at SOC, Then, Start */
	if (g_menuSel > g_menuLast)
		g_menuSel = 0;
	for (i = 0; i <= g_menuLast; i++)
	{
		g_menu[i].ok = CE_Ro_Ok;
		g_menu[i].back = CE_Ro_Back;
		g_menu[i].down = g_menu[i].up = CE_Ro_UpDown;
	}
	LCD_Clear();
	CE_Ro_Draw();
	/* live refresh: time left, power, the end of a run (Task08, every second; draws only) */
	g_uiPeriodicFn = CE_Ro_Draw;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);
}

/* Work Mode Set -> Run Once Mode: the last run's values to start from; "Then" back to the work
 * mode in use (when it is not Run Once), else the last run's choice */
void CE_RunOnceMenu_Open(void)
{
	s_roEdDir = s_roDir;
	s_roEdPower = s_roPower;
	s_roEdMin = s_roMin;
	s_roEdSoc = s_roSoc;
	if (g_storageMode <= WORKMODE_PEAK_SHAVING)
	{
		s_roEdPrev = g_storageMode;
		s_roEdThen = 1;
	}
	else
	{
		s_roEdPrev = s_roPrev;
		s_roEdThen = s_roThen;
	}
	s_roMsg = 0;
	g_menuSel = 0;
	CE_RoMenu();
}

/* ---- why did it restart ----
 *
 * CE_MODIFIED (added). System Information page 3 (Restarts), register CE_REG_RESTART_WHY / _BEFORE_MIN and the start line of
 * the SD card log say why the controller last started and how long it had run before. The chip's reset source
 * (RSID, kept by main()) tells power-on, a power dip, the watchdog and the reset pin apart; everything that
 * restarts on purpose ends in the watchdog (Reboot Device, after an update, Back + OK + Up) or in a jump to
 * the boot loader without any reset (the daily restart, the link watchdog, a serial update). So each of these
 * leaves a note in GPREG0 just before (CE_RESTART_NOTE, me3k/ce.h), and the fault handlers leave "crash" when
 * there is none. GPREG1 counts the minutes running, GPREG2 = ~GPREG1.
 * Decided at the first round of Task09 after CE_Init (the update mark is read by then), not in main(): a jump
 * from the TIMER3 interrupt starts the new firmware in handler mode, and that start most likely ends in a
 * watchdog reset a moment later; the note is cleared only after 5 s, so the second start still finds it.
 * Display and records only: nothing here can delay or stop a restart. */
/* the bits of RSID, the chip's reset source */
enum {
	RSID_POR  = 1,                           /* power-on */
	RSID_EXTR = 2,                           /* reset pin */
	RSID_WDTR = 4,                           /* watchdog */
	RSID_BODR = 8                            /* brown-out: a power dip */
};
uint8_t g_ceRsid;                            /* RSID as main() read it: RSID_... */
static uint8_t s_rrWhy = CE_RR_UNKNOWN;
static uint32_t s_rrBefore = 0xFFFFFFFFUL;   /* minutes it ran before; 0xFFFFFFFF = not known */
static uint32_t s_rrNote;                    /* GPREG0 as found: cleared after 5 s only if it is still that */
enum { RRST_OPEN, RRST_DECIDED, RRST_CLEARED };
static uint8_t s_rrState;                    /* RRST_...: not decided, decided, the note cleared */
static uint32_t s_rrMinute;                  /* the minutes last written to GPREG1 */

static uint16_t CE_Rr_Why(void)
{
	return s_rrWhy;
}

/* register 0x1289: 0xFFFF = not known, or 45.5 days and more */
static uint16_t CE_Rr_Before(void)
{
	return s_rrBefore > 0xFFFE ? 0xFFFF : (uint16_t)s_rrBefore;
}

static const char *CE_Rr_Text(uint8_t why)
{
	static const char *const k_rr[CE_RR_COUNT] = { "unknown", "power on", "power dip", "Reboot Device", "update",
		"daily restart", "DSP link lost", "Back+OK+Up", "watchdog", "crash", "reset pin", "serial update" };

	return s_rrState ? k_rr[why < CE_RR_COUNT ? why : 0] : "--";
}

/* "45 min", "13h 20min", "3d 04h"; "--" when not known */
static char *CE_Rr_Duration(char *p, uint32_t min, int known)
{
	if (!known || !s_rrState)
		p = CE_Str(p, "--");
	else if (min < 60)
		p = CE_Str(CE_Dec(p, min, 0), " min");
	else if (min < 24 * 60)
	{
		p = CE_Str(CE_Dec(p, min / 60, 0), "h ");
		if (min % 60 < 10)
			*p++ = '0';
		p = CE_Str(CE_Dec(p, min % 60, 0), "min");
	}
	else
	{
		p = CE_Str(CE_Dec(p, min / (24 * 60), 0), "d ");
		if (min / 60 % 24 < 10)
			*p++ = '0';
		p = CE_Str(CE_Dec(p, min / 60 % 24, 0), "h");
	}
	*p = 0;
	return p;
}

/* the start line of the SD card log: " (DSP link lost after 3d 04h)", no comma */
static char *CE_Rr_LogText(char *p)
{
	if (!s_rrState)
		return p;
	p = CE_Str(CE_Str(p, " ("), CE_Rr_Text(s_rrWhy));
	if (s_rrBefore != 0xFFFFFFFFUL)
		p = CE_Rr_Duration(CE_Str(p, " after "), s_rrBefore, 1);
	return CE_Str(p, ")");
}

/* Task09, every round (CE_Task09_Step) */
static void CE_Rr_Step(void)
{
	uint32_t now = OSTime, note, m, stamp = 0xCE5E0000UL | CE_VersionWord();
	uint8_t r = g_ceRsid, code, valid, other;

	if (!s_rrState)
	{
		if (!s_ceInitDone)
			return;
		note = CE_GPREG0;
		m = CE_GPREG1;
		code = (uint8_t)note;
		valid = note >> 16 == 0xCE5EUL && (uint8_t)(note >> 8) == (uint8_t)~code && code && code < CE_RR_COUNT;
		other = CE_GPREG3 != stamp;              /* another firmware ran before: an update that left no note */
		if (m == ~CE_GPREG2 && !other)           /* the minutes of another firmware are not ours */
			s_rrBefore = m;
		s_rrNote = note;
		if (r & RSID_POR)
			s_rrWhy = CE_RR_POWER;               /* what GPREG holds is from before: only the minutes, if a cell kept them */
		else if (r & RSID_BODR)
			s_rrWhy = CE_RR_DIP;
		else if (s_rrMark == ARMUPD_CARD)               /* boot loader 2.0 keeps the mark open for 45 s: also an older firmware's update */
			s_rrWhy = CE_RR_UPDATE;
		else if (s_rrMark == ARMUPD_SERIAL)
			s_rrWhy = CE_RR_SERIAL;
		else if (valid)
			s_rrWhy = code;
		else if (other)                          /* e.g. from CE 1.8 with boot loader 1.0, which writes 0x55 itself */
			s_rrWhy = CE_RR_UPDATE;
		else if (r & RSID_WDTR)
			s_rrWhy = CE_RR_WATCHDOG;
		else if (r & RSID_EXTR)
			s_rrWhy = CE_RR_PIN;
		else
			s_rrWhy = CE_RR_UNKNOWN;
		s_rrMinute = 0;
		CE_GPREG1 = 0;
		CE_GPREG2 = ~0UL;
		CE_GPREG3 = stamp;
		s_rrState = RRST_DECIDED;
		return;
	}
	if (s_rrState == RRST_DECIDED && now >= 5UL * OS_TICKS_PER_SEC)
	{
		if (CE_GPREG0 == s_rrNote)               /* not a note of a restart that is just under way (Back+OK+Up) */
			CE_GPREG0 = 0;
		s_rrState = RRST_CLEARED;
	}
	m = now / (60UL * OS_TICKS_PER_SEC);
	if (m != s_rrMinute)
	{
		s_rrMinute = m;
		CE_GPREG2 = ~m;                          /* a restart between the two: they disagree, "--" */
		CE_GPREG1 = m;
	}
}

/* ---- System Information: page 1 Build Information, page 2 Boot Loader, page 3 Restarts, page 4 RS485 ---- */

enum { BIPAGE_BUILD, BIPAGE_BOOT, BIPAGE_RESTARTS, BIPAGE_RS485, CE_BI_PAGES };
static void CE_Rs_Draw(void);
static void CE_Rs_Reset(void);


/* "V360" -> "V3.60"; anything that is not such a text -> "--" (no answer from the DSP yet) */
static char *CE_VerText(char *p, const uint8_t *v)
{
	uint8_t i;

	for (i = 0; i < 4; i++)
		if (v[i] < 0x21 || v[i] > 0x7E)
			return CE_Str(p, "--");
	*p++ = (char)v[0];
	*p++ = (char)v[1];
	*p++ = '.';
	*p++ = (char)v[2];
	*p++ = (char)v[3];
	return p;
}

static void CE_BuildInfo_Live(int on)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);     /* off before the function changes, then on: two writes */
	g_uiPeriodicFn = on ? CE_Rs_Draw : 0;   /* page 4: Task08 every second; Screen_Home clears it */
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, on != 0);
}

static void CE_BuildInfo_Back(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);     /* page 4's live draw off (as CE_Pyl_Back) */
	g_uiPeriodicFn = 0;
	NAV_POP_SEL();
	CE_Extras();
}

/* Page 2: Sofar's boot loader (flash 0x00000..0x17FFF, docs/bootloader.md), read with plain reads
 * through a volatile base so that GCC cannot treat the read of address 0 as a null pointer.
 * The CRC-32 of the whole area gives the version (CE_BootKind): the boot loaders' own text is
 * "V100" in all known ones. Worked out once (~70 ms; the watchdog is fed from Timer3). All v2 builds
 * show 2.0: they behave the same; the CRC beside it tells the build. */
static volatile uint32_t s_biBootBase;      /* 0 */
static uint32_t s_biBootCrc;
static uint8_t s_biBootDone, s_biPage;

static void CE_BuildInfo_Boot(void)
{
	uint32_t base = s_biBootBase, a, crc = 0xFFFFFFFFu;
	const volatile uint8_t *b = (const volatile uint8_t *)base;
	uint8_t k;

	if (s_biBootDone)
		return;
	for (a = 0; a < 0x18000u; a++)
	{
		crc ^= b[a];
		for (k = 0; k < 8; k++)
			crc = crc & 1 ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
	}
	s_biBootCrc = ~crc;
	s_biBootDone = 1;
}

static uint32_t CE_BootCrc(void)
{
	CE_BuildInfo_Boot();
	return s_biBootCrc;
}

/* the version text of the boot loader, 0 = not a known one */
static const char *CE_BootVer(void)
{
	static const char ver[2][4] = { "1.0", "2.0" };
	uint8_t kind = CE_BootKind(CE_BootCrc());

	return kind ? ver[kind - 1] : 0;
}

/* 8 hex digits, returns the end of the text */
static char *CE_Hex8(char *p, uint32_t v)
{
	int8_t i;

	for (i = 7; i >= 0; i--, v >>= 4)
		p[i] = "0123456789ABCDEF"[v & 15];
	p[8] = 0;
	return p + 8;
}

/* ---- Save an unknown boot loader to the SD card (page 2, OK) ----
 *
 * Offered only when the CRC-32 is not a known one (CE_BootKind). Writes flash 0x00000..0x17FFF, read with plain
 * reads, to BOOT-<CRC-32>.BIN in the card's root folder, so that the file can be checked against its
 * name. Nothing is written to the flash. The two known boot loaders hold no settings and no
 * serial number (those are in the EEPROM).
 *
 * FatFs has no lock here, and this task (6) can interrupt another one in the middle of a card access.
 * So it starts only at a moment when no task below it is ready: card accesses poll and never wait, so
 * a task that waits is not in one. From there to the end this task does not give the processor away.
 * That takes a few seconds (no exchange with the DSPs meanwhile) and is given up after BOOTSAVE_TICKS,
 * well before the 60 s of LinkWatchdog_Check. An energy log line due in these seconds is left out. The
 * watchdog is fed from the Timer3 interrupt; a second feed from here could break its sequence. */
#define BOOT_BYTES     0x18000UL
#define BOOTSAVE_TICKS (15UL * OS_TICKS_PER_SEC)
#define BOOTSAVE_MODE  (FA_WRITE | FA_CREATE_ALWAYS)

static void CE_Update_FindCard(void);        /* Software Update, below */

/* Wait until no task below the menu task is ready: none of them is in a card access then. 0 = never (2 s) */
int CE_Card_WaitFree(void)
{
	uint8_t i;

	for (i = 0; (OSRdyTbl[0] & 0x80) || OSRdyTbl[1]; i++)   /* tasks 7..15 */
	{
		if (i == 200)
			return 0;
		OSTimeDly(1);
	}
	return 1;
}

static int CE_BootSave_Write(const char *name)
{
	FIL_t fil;
	uint32_t base = s_biBootBase, ofs, bw, t0;
	int ok = 1;

	if (!CE_Card_WaitFree())
		return 0;
	t0 = OSTime;
	CE_Update_FindCard();
	if (g_invStatusNow.armFaults.w & ARMFAULT_SD)
		return 0;
	Sd_Mount();
	if (f_open(&fil, name, BOOTSAVE_MODE) != 0)
		return 0;
	for (ofs = 0; ok && ofs < BOOT_BYTES; ofs += 512)
		ok = f_write(&fil, (const void *)(base + ofs), 512, &bw) == 0 && bw == 512 && OSTime - t0 < BOOTSAVE_TICKS;
	return f_close(&fil) == 0 && ok;
}

static void CE_BootSave_Back(void)
{
	g_menuTimeout = MENU_TICKS;
	CE_BuildInfo_Back();
}

static void CE_BootSave(void)
{
	char name[20];
	int ok;

	*CE_Str(CE_Hex8(CE_Str(name, "BOOT-"), CE_BootCrc()), ".BIN") = 0;
	LCD_Clear();
	LCD_DrawText(0, 2, "Saving to the SD card...", 0);
	ok = CE_BootSave_Write(name);
	LCD_Clear();
	g_menu[0].back = CE_BootSave_Back;
	g_menu[0].ok = ok ? Menu_Nop : CE_BootSave;   /* not Back: OK held down would close the text at once */
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	g_menuTimeout = UPD_WARN_TICKS;          /* time to type the address; put back by Back and by CE_Home_DrawPage */
	if (ok)
	{
		LCD_DrawText(0, 0, "Thank you! Saved as", 0);
		LCD_DrawText(0, 1, name, 0);
		LCD_DrawText(0, 2, "on the SD card.", 0);
		LCD_DrawText(0, 4, "Please share this file", 0);
		LCD_DrawText(0, 5, "with us on GitHub:", 0);
		LCD_DrawText(0, 6, CE_BOOT_URL, 0);
		LCD_DrawText(0, 8, "Back: exit", 0);
		return;
	}
	LCD_DrawText(0, 1, "The file was not saved.", 0);
	LCD_DrawText(0, 3, "Is there an SD card in the", 0);
	LCD_DrawText(0, 4, "inverter, and can it be", 0);
	LCD_DrawText(0, 5, "written?", 0);
	LCD_DrawText(0, 8, "OK: try again   Back: exit", 0);
}

static void CE_BuildInfo_Draw(void);

static void CE_BuildInfo_Down(void)
{
	s_biPage = (uint8_t)((s_biPage + 1) % CE_BI_PAGES);
	CE_BuildInfo_Draw();
}

static void CE_BuildInfo_Up(void)
{
	s_biPage = (uint8_t)((s_biPage + CE_BI_PAGES - 1) % CE_BI_PAGES);
	CE_BuildInfo_Draw();
}

static void CE_BuildInfo(void)
{
	NAV_PUSH_SEL();
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = g_menu[0].ok = CE_BuildInfo_Back;
	g_menu[0].down = CE_BuildInfo_Down;        /* page 2: the boot loader, page 3: restarts, page 4: RS485 */
	g_menu[0].up = CE_BuildInfo_Up;
	s_biPage = BIPAGE_BUILD;
	CE_BuildInfo_Draw();
}

static void CE_BuildInfo_Draw(void)
{
	char line[PYL_COLS + 2];
	char date[12];

	LCD_Clear();
	g_menu[0].ok = CE_BuildInfo_Back;
	CE_BuildInfo_Live(s_biPage == BIPAGE_RS485);
	if (s_biPage == BIPAGE_RS485)
	{
		g_menu[0].ok = CE_Rs_Reset;
		CE_Rs_Draw();
		return;
	}
	if (s_biPage == BIPAGE_RESTARTS)
	{
		/* CE_MODIFIED (added): why it restarted (CE_Rr_Step); the running time and the bus guard count are
		 * also registers 0x1270..0x1272. Drawn when the page is opened (and on Down / Up), not live. */
		CE_Row(0, "Restarts", "3 of 4", "");
		CE_Rr_Duration(line, OSTime / (60UL * OS_TICKS_PER_SEC), 1);
		CE_Row(1, "Running for", line, "");
		CE_Row(2, "Last restart", CE_Rr_Text(CE_Rr_Why()), "");
		CE_Rr_Duration(line, s_rrBefore, s_rrBefore != 0xFFFFFFFFUL);
		CE_Row(3, "Uptime before", line, "");
		*CE_Dec(line, CE_Rs485_GuardCount(), 0) = 0;
		CE_Row(5, "RS485 bus guard", line, "");
		return;
	}
	if (s_biPage)
	{
		const char *ver = CE_BootVer();

		CE_Row(0, "Boot Loader", "2 of 4", "");
		CE_Row(1, "Boot loader version", ver ? ver : "?", "");
		CE_Hex8(line, s_biBootCrc);
		CE_Row(2, "Boot loader CRC", line, "");
		if (!ver)
		{
			g_menu[0].ok = CE_BootSave;
			LCD_DrawText(0, 5, "You have an unknown boot", 0);
			LCD_DrawText(0, 6, "loader. Press OK to share", 0);
			LCD_DrawText(0, 7, "it with the community.", 0);
		}
		return;
	}
	CE_Row(0, "Build Information", "1 of 4", "");   /* Down / Up: pages 2 to 4 */
	LCD_DrawText(0, 1, ME3K_CE_NAME, 0);
	/* label on the left, value right-aligned (CE_Row, 26 columns) */
	*CE_Str(CE_Str(line, "CE "), ME3K_CE_VERSION) = 0;
	CE_Row(2, "Version", line, "");
	CE_BuildDate(date);
	CE_Row(3, "Built on", date, "");
	*CE_VerText(CE_Str(line, "Sofar "), k_fwVersion) = 0;
	CE_Row(4, "Based on", line, "");
	*CE_VerText(CE_Str(CE_VerText(line, g_versionDigits), "  "), g_versionDigits + 4) = 0;
	CE_Row(5, g_versionDigits[0] >= 0x21 && g_versionDigits[0] <= 0x7E
			&& (MemCmp4(k_fwVersion, g_versionDigits) || MemCmp4(k_fwVersion, g_versionDigits + 4))
			? "DSP DIFFERS!" : "DSP versions", line, "");
	/* the heap area never handed to malloc (the least that was free since the start) of its size, bytes */
	*CE_Dec(CE_Str(CE_Dec(line, (int32_t)Heap_NeverUsed(), 0), " of "), (int32_t)(__heap_end - __heap_start), 0) = 0;
	CE_Row(6, "Free heap", line, "");
	/* the two hardware inputs read at start-up: the board (P0.19 / P0.20, g_keyPinsAlt: 0 = the
	 * older revision with the Wi-Fi module inside, keys on P0; 1 = the newer one with the Wi-Fi
	 * stick port, keys on P1, the ADC logic interface) and the screen setup (P0.6,
	 * g_lcdPanelType); docs/hardware.md, "Two revisions of the inverter" */
	CE_Row(7, "Board", g_keyPinsAlt == 0 ? "old, Wi-Fi inside" : "new, Wi-Fi stick", "");
	CE_Row(8, "Screen setup", g_lcdPanelType == LCDPANEL_OLD_V1 ? "v1" : "v2", "");
}

/* Page 4: the RS485 statistics (gcc/port/ce_rs485.c), live. Every row goes through CE_Row, which writes
 * the whole line: no LCD_Clear here (Task08 calls this every second, CE_BuildInfo_Draw clears once). A key
 * waits until the page is drawn (Task08 holds g_mtx1 here, Task06 takes it first); CE_Rs_Live is only a net.
 *   Answered           replies sent          Slowest reply  request in to reply out (10 ms steps)
 *   Bad CRC / shifted  wrong CRC / of them    Longest gap    between two 160 ms passes of the RS485 task
 *                      likely moved by a stray byte
 *   Broken frames      cut short, too long    Last request   since the last good request for us; with
 *   Line errors        UART errors, lost bytes               Meter Control on: "Port energy meter"
 *   Other bytes        not for us
 * OK: all counters 0 (carried out by Task07 within 0.16 s). */
static int CE_Rs_Live(void)
{
	return s_biPage == BIPAGE_RS485 && g_uiPeriodicFn == CE_Rs_Draw;
}

static void CE_Rs_Draw(void)
{
	CE_Rs485Stats s;
	char line[PYL_COLS + 2];
	uint8_t row;

	CE_Rs485_Get(&s);
	for (row = 0; row < 9 && CE_Rs_Live(); row++)
	{
		const char *label = "Last request", *unit = "";
		char *p = line;

		switch (row)
		{
		case 0: label = "RS485   OK: reset"; p = CE_Str(p, "4 of 4"); break;
		case 1: label = "Answered"; p = CE_Dec(p, (int32_t)s.answered, 0); break;
		case 2:
			label = "Bad CRC / shifted";
			p = CE_Dec(CE_Str(CE_Dec(p, (int32_t)s.badCrc, 0), "/"), (int32_t)s.shifted, 0);
			break;
		case 3: label = "Broken frames"; p = CE_Dec(p, (int32_t)s.broken, 0); break;
		case 4: label = "Line errors"; p = CE_Dec(p, (int32_t)s.lineErr, 0); break;
		case 5: label = "Other bytes"; p = CE_Dec(p, (int32_t)s.other, 0); break;
		case 6:
		case 7:
			label = row == 6 ? "Slowest reply" : "Longest gap";
			if (row == 6 ? s.slowestKnown : s.gapKnown)
			{
				p = CE_Dec(p, (int32_t)(row == 6 ? s.slowestMs : s.gapMs), 0);
				unit = "ms";
			}
			else
				p = CE_Str(p, "--");
			break;
		default:
			if (g_meterCtrl != SETTING_OFF)  /* the port polls the energy meter: no Modbus slave */
			{
				label = "Port";
				p = CE_Str(p, "energy meter");
			}
			else if (!s.haveReq)
				p = CE_Str(p, "none yet");
			else if (s.lastReqS < 100000UL)
			{
				p = CE_Dec(p, (int32_t)s.lastReqS, 0);
				unit = "s ago";
			}
			else
			{
				p = CE_Dec(p, (int32_t)(s.lastReqS / 3600), 0);
				unit = "h ago";
			}
			break;
		}
		*p = 0;
		CE_Row(row, label, line, unit);
	}
}

static void CE_Rs_Reset(void)
{
	CE_Rs485_ResetRequest();
}

/* ---- Software Update from one Community Edition to another: the DSP update can be left out ----
 *
 * Every Community Edition image ends with a marker, "FWR_COMM_ED_v<version> DSP_<version>"
 * (gcc/version.h). When "Update(PCS)" is chosen and
 *   - the ARM file the boot loader will install (1.0: ARM.hex, 2.0: ARM.bin, else ARM.hex; an unknown
 *     boot loader: both files, with the same marker) ends with that marker,
 *   - the card also holds a DSP file (otherwise there is nothing to leave out),
 *     and the card is there (looked for at this moment, see CE_Update_FindCard),
 *   - the DSPs answered the last exchange and both report the DSP version the marker names,
 * a screen says so and offers to skip the DSP update (the default) or to force it. A DSP
 * update takes minutes and is the part of an update that fails most often; here the DSPs
 * already run what the files hold.
 * In every other case (a vendor image, a DSP on another version or silent, no card) the
 * update starts at once and does what it always did. The screen only sets one flag, which makes
 * the DSP part behave as if the card held no DSP files: the path of the "community update",
 * which is the one used on an inverter. */

#define UPD_TAIL 256                         /* bytes read from the end of the file */

#define UPD_BUF  512                         /* a sector: reading the whole file */

static uint8_t s_updTail[UPD_BUF];           /* the first UPD_TAIL bytes for the marker, all for CE_UpdFile_Read */
static char s_updNewVer[ME3K_CE_MARK_LEN];   /* version text from the marker of the file on the card */
static uint8_t s_updSkipDsp;                 /* this update leaves the DSPs alone */

/* For Dsp_UpdateBothFromSd (src/app/events_defaults.c) */
int CE_Update_SkipDsp(void)
{
	return s_updSkipDsp;
}

static int CE_HexDigit(uint8_t c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	return -1;
}

/* The last ME3K_CE_MARK_LEN data bytes of an Intel hex text whose end is in buf[0..n).
 * Records that are not data (extended address, start address, end of file) are passed over.
 * 1 = found, and every record read had a correct checksum. */
static int CE_HexTailData(const uint8_t *buf, uint32_t n, uint8_t *out)
{
	uint32_t i = 0, k, j, got = 0;
	uint8_t rec[40], len, sum;
	int hi, lo;

	if (n == UPD_TAIL)                       /* the buffer may start inside a record: go to the next line */
	{
		while (i < n && buf[i] != '\n')
			i++;
	}
	for (;;)
	{
		while (i < n && buf[i] != ':')
			i++;
		if (i + 11 > n)                      /* no further complete record */
			break;
		i++;
		hi = CE_HexDigit(buf[i]);
		lo = CE_HexDigit(buf[i + 1]);
		if (hi < 0 || lo < 0)
			return 0;
		len = (uint8_t)(hi * 16 + lo);
		if (len > sizeof rec - 5 || i + 2u * (len + 5u) > n)
			return 0;
		for (k = 0, sum = 0; k < len + 5u; k++)   /* length, address (2), type, data, checksum */
		{
			hi = CE_HexDigit(buf[i + 2 * k]);
			lo = CE_HexDigit(buf[i + 2 * k + 1]);
			if (hi < 0 || lo < 0)
				return 0;
			rec[k] = (uint8_t)(hi * 16 + lo);
			sum = (uint8_t)(sum + rec[k]);
		}
		if (sum != 0)
			return 0;
		i += 2 * (len + 5u);
		if (rec[3] != 0)                     /* not a data record */
			continue;
		for (k = 0; k < len; k++)            /* keep the last ME3K_CE_MARK_LEN data bytes */
		{
			for (j = 0; j < ME3K_CE_MARK_LEN - 1; j++)
				out[j] = out[j + 1];
			out[ME3K_CE_MARK_LEN - 1] = rec[4 + k];
			got++;
		}
	}
	return got >= ME3K_CE_MARK_LEN;
}

/* m = the last 32 bytes of an image. 1 = it is the marker: ver gets the version text, dsp the
 * four characters of the DSP version. The text is checked strictly; anything unexpected
 * means "not a Community Edition image", and the update then runs the normal way. */
static int CE_ParseMarker(const uint8_t *m, char *ver, uint8_t *dsp)
{
	static const char pre[] = ME3K_CE_MARK_PREFIX, mid[] = ME3K_CE_MARK_DSP;
	uint8_t i = 0, k, n = 0;

	for (k = 0; pre[k]; k++, i++)
		if (m[i] != (uint8_t)pre[k])
			return 0;
	while (i < ME3K_CE_MARK_LEN && ((m[i] >= '0' && m[i] <= '9') || m[i] == '.') && n < 8)
		ver[n++] = (char)m[i++];
	ver[n] = 0;
	if (n == 0)
		return 0;
	for (k = 0; mid[k]; k++, i++)
		if (i >= ME3K_CE_MARK_LEN || m[i] != (uint8_t)mid[k])
			return 0;
	for (k = 0; k < 4; k++, i++)
	{
		if (i >= ME3K_CE_MARK_LEN || m[i] < 0x21 || m[i] > 0x7E)
			return 0;
		dsp[k] = m[i];
	}
	for (; i < ME3K_CE_MARK_LEN; i++)
		if (m[i] != 0)
			return 0;
	return 1;
}

/* 1 = the file ends with the Community Edition's marker */
static int CE_Update_FileMarker(int isHex, char *ver, uint8_t *dsp)
{
	FIL_t fil;
	uint8_t mark[ME3K_CE_MARK_LEN];
	uint32_t size, ofs, br = 0, j;
	int ok;

	Sd_Mount();
	if (f_open(&fil, isHex ? k_pathArmHex : k_pathArmBin, FA_READ) != 0)
		return 0;
	size = fil.fsize;
	ofs = size > UPD_TAIL ? size - UPD_TAIL : 0;
	ok = f_lseek(&fil, ofs) == 0 && f_read(&fil, s_updTail, UPD_TAIL, &br) == 0 && br == size - ofs;
	f_close(&fil);
	if (!ok)
		return 0;
	for (j = 0; j < ME3K_CE_MARK_LEN; j++)
		mark[j] = 0xFF;
	if (isHex)
	{
		if (!CE_HexTailData(s_updTail, br, mark))
			return 0;
	}
	else
	{
		if (br < ME3K_CE_MARK_LEN)
			return 0;
		for (j = 0; j < ME3K_CE_MARK_LEN; j++)
			mark[j] = s_updTail[br - ME3K_CE_MARK_LEN + j];
	}
	return CE_ParseMarker(mark, ver, dsp);
}

/* ---- Warning before an update that is likely to brick the inverter ----
 *
 * The boot loader erases the application and then installs the file from the card. The two known
 * ones do not read the same file (docs/bootloader.md), and Sofar's update menu looks only whether
 * ARM.hex or ARM.bin is there:
 *   1.0 (v1)           erases first, reads only ARM.hex. Sofar's 3.60 and 3.64 packages have only
 *                      ARM.bin: the screen stays blank until a card with ARM.hex is put in.
 *   2.0 (v2)           ARM.bin, else ARM.hex.
 * So before anything is written or sent to the DSPs: is the file there that this boot loader
 * installs (an unknown one: both)? If not, two pages say so. It only warns: "Update anyway" goes on
 * as without the check. The update takes an empty file too, and both boot loaders then erase and
 * install nothing. When the files are there, they are read as a whole (CE_Update_Content). */


enum { UPD_OK, UPD_NO_HEX, UPD_ONE_OF_TWO, UPD_EMPTY_BIN, UPD_EMPTY_HEX, UPD_NO_FILES,
	UPD_BAD_HEX, UPD_BAD_BIN, UPD_READ_HEX, UPD_READ_BIN, UPD_DIFFER, UPD_NOT_CHECKED,
	UPD_LEFT };                              /* Back during the check: no warning, back to the menu */
enum { FILE_NONE, FILE_EMPTY, FILE_THERE };

static uint8_t s_updWarn;                    /* UPD_... of the warning on the screen */

/* FILE_NONE = the card was read and the file is not there (4, 5: no such file, no such folder). Any
 * other error counts as "there": CE_Update_Content then tries again and says "cannot be read". */
static uint8_t CE_Update_HasFile(const char *path)
{
	FIL_t fil;
	uint8_t have = FILE_THERE;
	int res = f_open(&fil, path, FA_READ);

	if (res == 4 || res == 5)
		return FILE_NONE;
	if (res == 0)
	{
		if (fil.fsize == 0)
			have = FILE_EMPTY;
		f_close(&fil);
	}
	return have;
}

/* ---- Reading the whole file before an update ----
 *
 * Boot loader 1.0 (and 2.0 with ARM.hex) drops a record with a wrong checksum without a word, puts
 * everything after it too low, ends the update and starts the result: the card cannot repair that.
 * So the file is read here first, by the rules of their parser (CE_UpdFile_Char). ARM.bin has no
 * checksum; a fault in it shows only against ARM.hex, when that is on the card too.
 *
 * FatFs has no lock: as in CE_BootSave_Write a piece starts only when no lower task is ready. After each
 * piece (8 KB) the others run, so the exchange with the DSPs and the battery goes on. Another task may mount
 * the card in between; the open file is then invalid, and it is opened again at the same place. */
#define UPD_PIECE      16                    /* sectors read without a break */
#define UPD_TICKS      (30UL * OS_TICKS_PER_SEC)   /* both files; a card slower than that: "could not be checked" */
#define UPD_IMAGE      0x18000UL             /* where the image starts, and the most it can have (to 0x7FFFF) */
#define UPD_IMAGE_MAX  0x68000UL

enum { CHK_NONE, CHK_GOOD, CHK_BAD, CHK_READ, CHK_TIME, CHK_LEFT };
enum { HEX_START, HEX_BYTES, HEX_CR, HEX_LF };

static struct
{
	uint32_t len, crc;                       /* data bytes of the image so far, their CRC-32 */
	uint8_t vec[8];                          /* the first 8: stack, reset */
	uint16_t upper, addr;                    /* hex: address of the record */
	uint8_t st, n, half, b, ll, type, sum;   /* hex: place in the record */
	uint8_t last, end;                       /* hex: no more data may come; the end record was read */
} s_uf;

static void CE_UpdFile_Byte(uint8_t b)
{
	uint8_t k;

	if (s_uf.len < sizeof s_uf.vec)
		s_uf.vec[s_uf.len] = b;
	s_uf.len++;
	s_uf.crc ^= b;
	for (k = 0; k < 8; k++)
		s_uf.crc = s_uf.crc & 1 ? (s_uf.crc >> 1) ^ 0xEDB88320u : s_uf.crc >> 1;
}

/* One character of ARM.hex. 0 = the boot loaders would not install this file right. Their parser
 * takes the records as they come and writes page after page, whatever the addresses say; a page
 * must fill to exactly 256 bytes, and a record of type 3, 4, 5 fills it up. So: upper case, CR LF, sums
 * right, addresses without a gap, and data after type 3, 4, 5 only when the page was full. */
static int CE_UpdFile_Char(uint8_t c)
{
	int d;
	uint8_t b;

	switch (s_uf.st)
	{
	case HEX_START:
		s_uf.n = s_uf.half = s_uf.sum = 0;
		s_uf.st = HEX_BYTES;
		return c == ':' && !s_uf.end;
	case HEX_CR:
		s_uf.st = HEX_LF;
		return c == '\r';
	case HEX_LF:
		s_uf.st = HEX_START;
		return c == '\n';
	default:
		break;
	}
	d = CE_HexDigit(c);
	if (d < 0 || c >= 'a')
		return 0;
	if (!s_uf.half)
	{
		s_uf.half = 1;
		s_uf.b = (uint8_t)(d << 4);
		return 1;
	}
	s_uf.half = 0;
	b = (uint8_t)(s_uf.b | d);
	s_uf.sum = (uint8_t)(s_uf.sum + b);
	if (s_uf.n == 0)
	{
		s_uf.ll = b;
		if (b > 32)
			return 0;
	}
	else if (s_uf.n < 3)
		s_uf.addr = (uint16_t)(s_uf.addr << 8 | b);
	else if (s_uf.n == 3)
	{
		s_uf.type = b;
		switch (b)
		{
		case 0:                              /* data */
			if (s_uf.ll == 0 || s_uf.last || (s_uf.addr & 0xFF) + s_uf.ll > 256
				|| ((uint32_t)s_uf.upper << 16 | s_uf.addr) != UPD_IMAGE + s_uf.len)
				return 0;
			break;
		case 1:                              /* the end */
			if (s_uf.ll != 0)
				return 0;
			s_uf.end = 1;
			break;
		case 4:                              /* upper half of the address */
			if (s_uf.ll != 2)
				return 0;
			s_uf.last = (s_uf.len & 0xFF) != 0;
			break;
		case 3:                              /* start address: not used */
		case 5:
			if (s_uf.ll != 4)
				return 0;
			s_uf.last = (s_uf.len & 0xFF) != 0;
			break;
		default:                             /* 2 too: the boot loaders ignore it, so its addresses do not count */
			return 0;
		}
	}
	else if (s_uf.n < s_uf.ll + 4)
	{
		if (s_uf.type == 0)
			CE_UpdFile_Byte(b);
		else if (s_uf.type == 4)
			s_uf.upper = (uint16_t)(s_uf.upper << 8 | b);
	}
	else
	{
		s_uf.st = HEX_CR;
		return s_uf.sum == 0;
	}
	s_uf.n++;
	return 1;
}

/* The whole file was read: complete, not too long, and it starts as a program for this controller */
static int CE_UpdFile_End(int isHex)
{
	uint32_t sp = (uint32_t)s_uf.vec[3] << 24 | (uint32_t)s_uf.vec[2] << 16 | (uint32_t)s_uf.vec[1] << 8 | s_uf.vec[0];
	uint32_t pc = (uint32_t)s_uf.vec[7] << 24 | (uint32_t)s_uf.vec[6] << 16 | (uint32_t)s_uf.vec[5] << 8 | s_uf.vec[4];

	if (isHex && (!s_uf.end || s_uf.st != HEX_START))
		return 0;
	return s_uf.len >= sizeof s_uf.vec && s_uf.len <= UPD_IMAGE_MAX
		&& sp >= 0x10000000u && sp <= 0x10008000u && (sp & 3) == 0
		&& (pc & 1) && pc > UPD_IMAGE && pc < UPD_IMAGE + s_uf.len;
}

/* Read and check one file: CHK_... ; length and CRC-32 of its data are then in s_uf. t0 = start of the check */
static uint8_t CE_UpdFile_Read(int isHex, uint32_t t0)
{
	FIL_t fil;
	char line[8];
	uint32_t size = 0, ofs = 0, want, br, j;
	uint8_t i, opened = 0, known = 0, tries = 0, isOpen = 0, res;

	memset(&s_uf, 0, sizeof s_uf);
	s_uf.crc = 0xFFFFFFFFu;
	for (;;)
	{
		res = g_key == KEY_BACK ? CHK_LEFT   /* Task05 sets it while this runs */
			: OSTime - t0 > UPD_TICKS || !CE_Card_WaitFree() ? CHK_TIME
			: g_invStatusNow.armFaults.w & ARMFAULT_SD ? CHK_READ   /* pulled out: an access would hold everything up for 1 s */
			: 0;
		if (res)
			break;
		for (i = 0; i < UPD_PIECE; i++)
		{
			if (!opened)
			{
				if (f_open(&fil, isHex ? k_pathArmHex : k_pathArmBin, FA_READ) != 0)
					break;
				isOpen = 1;
				if (known && fil.fsize != size)
				{
					res = CHK_READ;          /* another card */
					break;
				}
				size = fil.fsize;
				known = 1;
				if (size > (isHex ? 4 * UPD_IMAGE_MAX : UPD_IMAGE_MAX))   /* no need to read it */
				{
					res = CHK_BAD;
					break;
				}
				if (ofs && f_lseek(&fil, ofs) != 0)
					break;
				opened = 1;
			}
			want = size - ofs < UPD_BUF ? size - ofs : UPD_BUF;
			if (want == 0)
			{
				res = CE_UpdFile_End(isHex) ? CHK_GOOD : CHK_BAD;
				break;
			}
			if (f_read(&fil, s_updTail, want, &br) != 0 || br != want)
				break;
			for (j = 0; j < want; j++)
			{
				if (!isHex)
					CE_UpdFile_Byte(s_updTail[j]);
				else if (!CE_UpdFile_Char(s_updTail[j]))
				{
					res = CHK_BAD;
					break;
				}
			}
			if (res)
				break;
			ofs += want;
			tries = 0;
		}
		if (res)                             /* a result: close the file, done */
			break;
		if (i < UPD_PIECE)                   /* an error: twice more from the same place */
		{
			opened = 0;
			if (isOpen)
				f_close(&fil);
			isOpen = 0;
			if (++tries == 3)
			{
				res = CHK_READ;
				break;
			}
			Sd_ReadCsd();                    /* sets the flag when the card is gone */
		}
		if (size)
		{
			*CE_Dec(line, (int32_t)(ofs / (size / 100 + 1)), 0) = 0;
			CE_Row(4, isHex ? "ARM.hex" : "ARM.bin", line, "%");
		}
		OSTimeDly(1);
	}
	if (isOpen)
		f_close(&fil);
	return res;
}

/* Both files as far as they count for this boot loader: first the one it installs, then the other one,
 * only to compare: a fault in that one alone does not matter. An unknown boot loader: both count. */
static uint8_t CE_Update_Content(uint32_t boot, uint8_t hex, uint8_t bin)
{
	uint32_t t0 = OSTime, len = 0, crc = 0;
	uint8_t kind = CE_BootKind(boot);
	uint8_t k, r, res = UPD_OK, isHex = !(kind == BOOTKIND_V2 && bin == FILE_THERE), err;

	LCD_Clear();
	LCD_DrawText(0, 2, "Checking the files on the", 0);
	LCD_DrawText(0, 3, "SD card...", 0);
	LCD_DrawText(0, 8, "Back: cancel", 0);
	for (k = 0; k < 2 && res == UPD_OK; k++, isHex = !isHex)
	{
		if ((isHex ? hex : bin) != FILE_THERE)
			continue;
		r = CE_UpdFile_Read(isHex, t0);
		if (r == CHK_BAD)                    /* once more: the card's data come without a check */
			r = CE_UpdFile_Read(isHex, t0);
		if (r == CHK_LEFT)
			res = UPD_LEFT;
		else if (k == 0 || kind == BOOTKIND_UNKNOWN)
		{
			if (r == CHK_BAD)
				res = isHex ? UPD_BAD_HEX : UPD_BAD_BIN;
			else if (r == CHK_READ)
				res = isHex ? UPD_READ_HEX : UPD_READ_BIN;
			else if (r == CHK_TIME)
				res = UPD_NOT_CHECKED;
		}
		if (k == 0)
		{
			len = s_uf.len;
			crc = s_uf.crc;
		}
		else if (res == UPD_OK && (r == CHK_GOOD || (r == CHK_BAD && !isHex)) && (len != s_uf.len || crc != s_uf.crc))
			res = UPD_DIFFER;
	}
	/* The supervisor task waited for this one (g_mtx1) and has a second's tick for each second passed.
	 * Run in one go, they could add the same quarter of an hour to the energy files more than once. */
	if (g_semTask08->OSEventCnt > 1)
		OSSemSet(g_semTask08, 1, &err);
	return res;
}

static uint8_t CE_Update_Check(void)
{
	uint32_t boot = CE_BootCrc();
	uint8_t hex, bin, res;

	Sd_Mount();
	hex = CE_Update_HasFile(k_pathArmHex);
	bin = CE_Update_HasFile(k_pathArmBin);
	if (hex == FILE_NONE && bin == FILE_NONE)
		return UPD_NO_FILES;                 /* not a brick: the DSPs at most, then "Update ARM Fail!" */
	if (CE_BootKind(boot) == BOOTKIND_V1)    /* ARM.hex only */
		res = hex == FILE_THERE ? UPD_OK : UPD_NO_HEX;
	else if (CE_BootKind(boot) == BOOTKIND_V2)   /* ARM.bin when it is there, also an empty one; else ARM.hex */
	{
		if (bin != FILE_NONE)
			res = bin == FILE_THERE ? UPD_OK : UPD_EMPTY_BIN;
		else
			res = hex == FILE_THERE ? UPD_OK : UPD_EMPTY_HEX;
	}
	else
		res = hex == FILE_THERE && bin == FILE_THERE ? UPD_OK : UPD_ONE_OF_TWO;
	return res == UPD_OK ? CE_Update_Content(boot, hex, bin) : res;
}

/* The marker of the image that will be installed */
static int CE_Update_ReadMarker(char *ver, uint8_t *dsp)
{
	uint32_t boot = CE_BootCrc();
	char ver2[ME3K_CE_MARK_LEN];
	uint8_t dsp2[4], i;

	if (CE_BootKind(boot) == BOOTKIND_V1)
		return CE_Update_FileMarker(1, ver, dsp);
	if (CE_BootKind(boot) == BOOTKIND_V2)
	{
		Sd_Mount();
		return CE_Update_FileMarker(CE_Update_HasFile(k_pathArmBin) == FILE_NONE, ver, dsp);
	}
	if (!CE_Update_FileMarker(1, ver, dsp) || !CE_Update_FileMarker(0, ver2, dsp2) || MemCmp4(dsp, dsp2))
		return 0;
	for (i = 0; ver[i] && ver[i] == ver2[i]; i++)
		;
	return ver[i] == ver2[i];
}

static void CE_UpdAsk_Draw(void)
{
	LCD_DrawText(0, 6, " Skip DSP update (faster) ", g_menuSel == 0);
	LCD_DrawText(0, 7, " Force DSP update         ", g_menuSel == 1);
}

static void CE_UpdAsk_UpDown(void)
{
	g_menuSel = !g_menuSel;
	CE_UpdAsk_Draw();
}

/* Sofar's update, once Task09 is off the card: it may be inside a log write or its card check
 * (the menu task interrupts it; FatFs is built without locking). After 2 s it goes on anyway: the
 * update is the way out of a hung system. From here on CE_Card_Taken keeps Task09 away. */
static void CE_Update_Run(void)
{
	CE_Card_WaitFree();
	ArmUpdate_Start();
}

static void CE_UpdAsk_Ok(void)
{
	s_updSkipDsp = g_menuSel == 0;
	CE_Update_Run();
}

static void CE_UpdAsk_Show(void)
{
	char line[48];                           /* "installed v", the version, ", new v" and up to 8 of the marker: more than a row */
	uint8_t i;

	g_menuSel = 0;                           /* skip is the default */
	g_menuLast = 1;
	for (i = 0; i < 2; i++)
	{
		g_menu[i].ok = CE_UpdAsk_Ok;
		g_menu[i].back = Menu_Update;        /* back to the Update menu, nothing started */
		g_menu[i].down = g_menu[i].up = CE_UpdAsk_UpDown;
	}
	LCD_Clear();
	LCD_DrawText(0, 0, "Community Edition update", 0);
	CE_Line(1, line, CE_Str(CE_Str(CE_Str(CE_Str(line, "installed v"), ME3K_CE_VERSION), ", new v"), s_updNewVer));
	CE_Line(3, line, CE_Str(CE_VerText(CE_Str(line, "Both DSPs run "), g_versionDigits), ":"));
	LCD_DrawText(0, 4, "no DSP update is needed.", 0);
	CE_UpdAsk_Draw();
	LCD_DrawText(0, 8, "OK: start   Back: cancel", 0);
}

/* 1 = the DSPs answer. The flag (g_sysFlags.b0.dspReplied) only tells whether the LAST exchange with
 * them got its answer (src/app/ilink_req.c), and one late answer is enough to clear it: on an
 * inverter that runs normally the question was then left out and the DSPs were updated again.
 * So when it is clear, wait for the next exchanges (Task09 makes one every second and does not
 * need the lock this menu task holds; the watchdog is fed by a timer) and look again. */
static int CE_Update_DspsAnswer(void)
{
	uint8_t i;

	for (i = 0; i < 15; i++)                 /* up to 1.5 s */
	{
		if (SYS_FLAGS_NOW.b0.byte & SYSF_B0_DSP_REPLIED)
			return 1;
		OSTimeDly(10);
	}
	return (SYS_FLAGS_NOW.b0.byte & SYSF_B0_DSP_REPLIED) != 0;
}

/* The firmware looks for a card only every 10 s (Task09_PeriodicJobs). A card put in just before
 * the key is therefore still "not there", the question below was left out, and the update, which
 * starts the card itself, went on to program the DSPs (seen on an inverter: card in, straight to
 * the menu). So look for the card now, the way ArmUpdate_Start does, when the flag says there is
 * none. Four tries, as many as ArmUpdate_Start: a card that starts slowly must not get past the
 * warning below. If it is still not found, nothing changes: ArmUpdate_Start tries again itself and
 * says so when there is no card. */
static void CE_Update_FindCard(void)
{
	uint8_t tries;

	for (tries = 0; tries < 4 && (g_invStatusNow.armFaults.w & ARMFAULT_SD); tries++)
	{
		SD_Init();
		SoftDelay(1);
		Sd_ReadCsd();                        /* sets or clears the flag */
	}
}

/* The question about the DSPs, or the update */
static void CE_Update_Go(void)
{
	uint8_t dsp[4];

	CE_Card_WaitFree();                      /* also after a key on the warning; see CE_Update_Run */
	if (!(g_invStatusNow.armFaults.w & ARMFAULT_SD)   /* card present (if not, the update says so) */
		&& CE_Update_ReadMarker(s_updNewVer, dsp)
		&& Dsp_AnyFileOnCard()
		&& !MemCmp4(dsp, g_versionDigits) && !MemCmp4(dsp, g_versionDigits + 4)
		&& CE_Update_DspsAnswer())
	{
		CE_UpdAsk_Show();
		return;
	}
	CE_Update_Run();
}

static void CE_UpdWarn_Back(void)
{
	g_menuTimeout = MENU_TICKS;
	Menu_Update();
}

static void CE_UpdWarn_Choice(void)
{
	LCD_DrawText(0, 6, " Cancel                   ", g_menuSel == 0);
	LCD_DrawText(0, 7, " Update anyway            ", g_menuSel == 1);
}

static void CE_UpdWarn_UpDown(void)
{
	g_menuSel = !g_menuSel;
	CE_UpdWarn_Choice();
}

static void CE_UpdWarn_Ok(void)
{
	if (g_menuSel == 0)
	{
		CE_UpdWarn_Back();
		return;
	}
	g_menuTimeout = MENU_TICKS;
	CE_Update_Go();                          /* may ask about the DSPs, when the marker of the file can be read */
}

static void CE_UpdWarn_Page2(void)
{
	uint8_t i;

	g_menuSel = 0;                           /* Cancel is the default */
	g_menuLast = 1;
	for (i = 0; i < 2; i++)
	{
		g_menu[i].ok = CE_UpdWarn_Ok;
		g_menu[i].back = CE_UpdWarn_Back;
		g_menu[i].down = g_menu[i].up = CE_UpdWarn_UpDown;
	}
	LCD_Clear();
	CE_Row(0, "WARNING", "2 of 2", "");
	if (s_updWarn < UPD_BAD_HEX)
	{
		LCD_DrawText(0, 1, s_updWarn == UPD_NO_HEX ? "Copy ARM.hex to the folder" : "Copy both files to folder", 0);
		LCD_DrawText(0, 2, "ES3000firmware first.", 0);
	}
	else
	{
		LCD_DrawText(0, 1, "Copy the files to the card", 0);
		LCD_DrawText(0, 2, "again, or use another one.", 0);
	}
	LCD_DrawText(0, 3, "Files and help:", 0);
	LCD_DrawText(0, 4, CE_URL, 0);
	CE_UpdWarn_Choice();
	LCD_DrawText(0, 8, "OK: select    Back: cancel", 0);
}

static void CE_UpdWarn_Show(void)
{
	static const char brick[] = "This is likely to BRICK", blank[] = "the inverter: blank screen",
		good[] = "until a card with a good", file[] = "file is put in.", empty[] = "empty.",
		hexOn[] = "ARM.hex on this card is", binOn[] = "ARM.bin on this card is", cannot[] = "cannot be read.",
		wrong[] = "damaged, or not for this", inv[] = "inverter.";
	static const char *const text[11][7] =   /* UPD_NO_HEX .. UPD_NOT_CHECKED */
	{
		{ brick, blank, "until a card with ARM.hex", "is put in.", "", "Boot loader 1.0 needs it.", "It is missing or empty." },
		{ "This could BRICK the", "inverter.", "", "Boot loader not known. It", "may need both ARM.hex and", "ARM.bin. At least one is", "missing or empty." },
		{ brick, blank, good, file, "", "ARM.bin on this card is", empty },
		{ brick, blank, good, file, "", "ARM.hex on this card is", empty },
		{ "No firmware file found:", "ARM.hex and ARM.bin are", "not on this card.", "", "The update will fail, the", "old version stays.", "" },
		{ brick, "the inverter. A good card", "may NOT repair it.", "", hexOn, wrong, inv },
		{ brick, blank, good, file, binOn, wrong, inv },
		{ brick, blank, good, file, "", "ARM.hex on this card", cannot },
		{ brick, blank, good, file, "", "ARM.bin on this card", cannot },
		{ "ARM.hex and ARM.bin on", "this card are not the same", "firmware. One of them may", "be damaged or from another", "version.", "", "" },
		{ "The files on this card", "could not be checked.", "", "If they are damaged, the", "update can BRICK the", inv, "" },
	};
	static const char *const unknown[4] = { "This could BRICK the", inv, "", "Boot loader not known." };
	uint32_t boot = CE_BootCrc();
	uint8_t i, kind = CE_BootKind(boot), known = kind != BOOTKIND_UNKNOWN;

	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CE_UpdWarn_Back;
	g_menu[0].ok = g_menu[0].down = g_menu[0].up = CE_UpdWarn_Page2;
	g_menuTimeout = UPD_WARN_TICKS;          /* put back by every way out, and by CE_Home_DrawPage */
	LCD_Clear();
	CE_Row(0, "WARNING", "1 of 2", "");
	for (i = 0; i < 7; i++)
		LCD_DrawText(0, (uint8_t)(i + 1), !known && i < 4 && (s_updWarn == UPD_BAD_HEX || s_updWarn == UPD_BAD_BIN)
			? unknown[i] : text[s_updWarn - 1][i], 0);
	if (s_updWarn == UPD_DIFFER && known)    /* with both on the card */
		LCD_DrawText(0, 7, kind == BOOTKIND_V1 ? "This inverter uses ARM.hex" : "This inverter uses ARM.bin", 0);
	if (s_updWarn == UPD_NO_FILES && Dsp_AnyFileOnCard())
		LCD_DrawText(0, 7, "DSP files will be written.", 0);
	LCD_DrawText(0, 8, "OK: next      Back: cancel", 0);
}

/* OK on "Update(PCS)" (src/app/menu_screens.c, Menu_Update) */
void CE_Update_Start(void)
{
	s_updSkipDsp = 0;
	CE_Card_WaitFree();                      /* see CE_Update_Run; the result does not matter */
	CE_Update_FindCard();
	if (!(g_invStatusNow.armFaults.w & ARMFAULT_SD)
		&& (s_updWarn = CE_Update_Check()) != UPD_OK)
	{
		if (s_updWarn == UPD_LEFT)
			Menu_Update();
		else
			CE_UpdWarn_Show();
		return;
	}
	CE_Update_Go();
}

#ifdef CE_CAN_MONITOR
/* ---- CAN Monitor (developer build option CE_CAN_MONITOR, see docs/pylontech-can.md) ----
 *
 * Not in a normal build: `t.cmd gccbuild --opt Og --link --define CE_CAN_MONITOR` adds it
 * (Community Extras -> CAN Monitor; about 2 KB of flash and 500 bytes of RAM).
 * Shows what arrives on the battery's CAN bus: one line per CAN ID with the length and the data of
 * its last frame and the number of frames since the screen was opened. It only listens.
 *   373 8 E50CF80C29012B01 45     11-bit ID, length, data, count
 *   18FF50E5 0011223344556677     29-bit ID, data
 * Active only while its screen is up: the CAN interrupt looks whether this screen is the one that
 * is being refreshed (g_uiPeriodicFn). There is no flag that could stay on, and nothing is stored.
 * RAM: CAN_IDS entries of 20 bytes. More IDs than that are counted ("24+"), not shown.
 * OK saves the list to the SD card, as lines of the event log of the day
 * (/20yy/Event/Ev_yy-mm-dd.csv), with the writer and the rules of that log: from the refresh in
 * Task08, one line per refresh, only while the screen is up.
 * The screen closes after CAN_OPEN_TICKS without a key (menu timeout, put back on leaving). */
#define CAN_IDS        24
#define CAN_ROWS       7
#define CAN_PAGES      ((CAN_IDS + CAN_ROWS - 1) / CAN_ROWS)
#define CAN_OPEN_TICKS 60000                 /* 10 minutes (the wait takes 16 bits) */
#define CAN_EXT        0x80000000u           /* in id: 29-bit */
#define CAN_ID_EXT_MASK 0x1FFFFFFFu          /* a 29-bit identifier */
#define CAN_ID_STD_MASK 0x7FFu               /* an 11-bit identifier */
#define CAN_RTR        0x40000000u           /* in id: remote frame (no data) */

typedef struct
{
	uint32_t id;
	uint8_t d[8];
	uint32_t count;
	uint8_t len;
} CanSeen_t;


static volatile CanSeen_t s_can[CAN_IDS];
static volatile uint8_t s_canN, s_canMore;
static uint32_t s_canStart, s_canErr0;
enum { CANSAVE_NOCARD = 0xFE, CANSAVE_DONE = 0xFF };
static uint8_t s_canSave;                    /* 0 no, 1.. next line to save, CANSAVE_ */
static uint8_t s_canWriting;                 /* 1 during the call of the event log's writer */

static void CE_Can_Draw(void);

/* CAN interrupt (BmsCan_OnRx), every frame */
void CE_Can_Record(uint32_t id, uint8_t ext, uint8_t rtr, const uint8_t *d0, const uint8_t *d4, uint8_t len)
{
	volatile CanSeen_t *e;
	uint8_t i, n = s_canN;

	if (g_uiPeriodicFn != CE_Can_Draw)
		return;
	id = (id & CAN_ID_EXT_MASK) | (ext ? CAN_EXT : 0) | (rtr ? CAN_RTR : 0);
	for (i = 0; i < n && s_can[i].id != id; i++)
		;
	if (i == CAN_IDS)
	{
		s_canMore = 1;
		return;
	}
	e = &s_can[i];
	if (i == n)
	{
		e->id = id;
		e->count = 0;
	}
	e->len = len > 8 ? 8 : len;
	for (n = 0; n < 4; n++)
	{
		e->d[n] = d0[n];
		e->d[n + 4] = d4[n];
	}
	e->count++;
	if (i == s_canN)
		s_canN = i + 1;                      /* visible only when it is complete */
}

static char *CE_Hex(char *p, uint32_t v, uint8_t digits)
{
	while (digits--)
	{
		uint8_t h = (v >> (digits * 4)) & 15;

		*p++ = (char)(h < 10 ? '0' + h : 'A' + h - 10);
	}
	return p;
}

/* entry number k in the order of the IDs; 0 = there is none. Copied so that a frame arriving
 * meanwhile cannot mix two messages (its count changes). */
static int CE_Can_Get(uint8_t k, CanSeen_t *c)
{
	uint8_t i, j, n = s_canN, rank;

	for (i = 0; i < n; i++)
	{
		for (rank = 0, j = 0; j < n; j++)
			if (s_can[j].id < s_can[i].id)
				rank++;
		if (rank == k)
			break;
	}
	if (i == n)
		return 0;
	c->id = s_can[i].id;
	do
	{
		c->count = s_can[i].count;
		c->len = s_can[i].len;
		for (j = 0; j < 8; j++)
			c->d[j] = s_can[i].d[j];
	} while (c->count != s_can[i].count);
	return 1;
}

/* "373 8 E50CF80C29012B01 45" / "18FF50E5 0011223344556677": at most PYL_COLS characters */
static char *CE_Can_Text(char *line, const CanSeen_t *c, uint8_t full)
{
	char *p = line;
	uint8_t j;

	if (c->id & CAN_EXT)
		p = CE_Hex(p, c->id & CAN_ID_EXT_MASK, 8);
	else
		p = CE_Hex(p, c->id & CAN_ID_STD_MASK, 3);
	*p++ = ' ';
	if (full || !(c->id & CAN_EXT))
	{
		*p++ = (char)('0' + c->len);
		*p++ = ' ';
	}
	if (c->id & CAN_RTR)
		p = CE_Str(p, "remote");
	else
		for (j = 0; j < c->len; j++)
			p = CE_Hex(p, c->d[j], 2);
	if (full || !(c->id & CAN_EXT))
	{
		if (!full)
			p = CE_Pad(line, p, 22);
		*p++ = ' ';
		p = CE_Dec(p, (int32_t)(full || c->count < 999 ? c->count : 999), 0);
	}
	return p;
}

/* one line of the list to the event log; in the refresh (Task08), see above */
static void CE_Can_SaveLine(void)
{
	CanSeen_t c;
	char line[48];
	char *p;

	if (CE_EvLog_NoCard())
	{
		s_canSave = CANSAVE_NOCARD;
		return;
	}
	if (!CE_Can_Get(s_canSave - 1, &c))
	{
		s_canSave = CANSAVE_DONE;
		return;
	}
	p = CE_Can_Text(CE_Str(line, "CAN "), &c, 1);
	s_canWriting = 1;
	EventCsv_Add((const uint8_t *)line, (uint8_t)(p - line));
	s_canWriting = 0;
	s_canSave++;
}

static void CE_Can_Draw(void)
{
	CanSeen_t c;
	char line[40];
	char *p;
	uint8_t i, n = s_canN, pages = n ? (n + CAN_ROWS - 1) / CAN_ROWS : 1;

	if (g_menuSel >= pages)
		g_menuSel = 0;
	p = CE_Dec(line, n, 0);
	p = CE_Str(p, s_canMore ? "+ IDs " : " IDs ");
	p = CE_Str(CE_Dec(p, (int32_t)((OSTime - s_canStart) / OS_TICKS_PER_SEC), 0), "s err ");
	p = CE_Dec(p, (int32_t)(*(volatile uint32_t *)&g_canErrCount - s_canErr0), 0);
	p = CE_Pad(line, p, 20);                 /* the font has no '/' */
	*p++ = (char)('1' + g_menuSel);
	p = CE_Str(p, " of ");
	*p++ = (char)('0' + pages);
	CE_Line(0, line, p);
	for (i = 0; i < CAN_ROWS; i++)
	{
		p = line;
		if (CE_Can_Get(g_menuSel * CAN_ROWS + i, &c))
			p = CE_Can_Text(line, &c, 0);
		else if (n == 0 && i == 2)
			p = CE_Str(line, "No CAN frame received");
		CE_Line(i + 1, line, p);
	}
	if (s_canSave && s_canSave < CANSAVE_NOCARD)
		CE_Can_SaveLine();
	if (s_canSave == CANSAVE_DONE)
		p = CE_Str(line, "Saved in the event log");
	else if (s_canSave == CANSAVE_NOCARD)
		p = CE_Str(line, "No SD card found");
	else if (s_canSave)
		p = CE_Dec(CE_Str(line, "Saving line "), s_canSave - 1, 0);
	else
		p = CE_Str(line, "OK: save list to SD card");
	CE_Line(8, line, p);
}

static void CE_Can_UpDown(void)
{
	uint8_t n = s_canN, pages = n ? (n + CAN_ROWS - 1) / CAN_ROWS : 1;

	if (g_key == KEY_UP)
		g_menuSel = g_menuSel ? g_menuSel - 1 : pages - 1;
	else if (g_key == KEY_DOWN)
		g_menuSel = g_menuSel + 1 < pages ? g_menuSel + 1 : 0;
}                                            /* the next refresh draws it */

static void CE_Can_Ok(void)
{
	if (s_canSave == 0 || s_canSave >= CANSAVE_NOCARD)
		s_canSave = 1;
}

static void CE_Can_Back(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);
	g_uiPeriodicFn = 0;                      /* from here on the interrupt records nothing */
	g_menuTimeout = MENU_TICKS;
	NAV_POP_SEL();
	CE_Extras();
}

static void CE_Can_Show(void)
{
	uint8_t i;

	NAV_PUSH_SEL();
	g_menuSel = 0;
	g_menuLast = CAN_PAGES - 1;
	for (i = 0; i < CAN_PAGES; i++)
	{
		g_menu[i].back = CE_Can_Back;
		g_menu[i].ok = CE_Can_Ok;
		g_menu[i].down = g_menu[i].up = CE_Can_UpDown;
	}
	s_canN = s_canMore = 0;
	s_canSave = 0;
	s_canStart = OSTime;
	s_canErr0 = *(volatile uint32_t *)&g_canErrCount;
	g_menuTimeout = CAN_OPEN_TICKS;
	LCD_Clear();
	__asm volatile ("" ::: "memory");        /* the list is empty before the interrupt sees the screen */
	g_uiPeriodicFn = CE_Can_Draw;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);
}

static void CE_Can_Closed(void)
{
	if (g_menuTimeout == CAN_OPEN_TICKS)
		g_menuTimeout = MENU_TICKS;
}

static int CE_Can_Writing(void)
{
	return s_canWriting;
}
#endif /* CE_CAN_MONITOR */

/* ---- Wi-Fi Module (Community Extras) ----
 * What the Wi-Fi module (built in, or the plug-in stick of newer units) says about itself: its connection, router, IP address, mode, own
 * access point, versions; its passwords behind the installer password. See docs/wifi-interface.md.
 *
 * The module is a Hi-Flying style serial-to-Wi-Fi module on UART0 that takes AT commands in its
 * command mode. A read: "+++", "a" (command mode; if no "a" comes the module may already be in
 * command mode, then "AT+" must be answered), the read-only queries of k_wfCmd, and always
 * "AT+ENTM" at the end, which puts the module back into its normal (pass-through) mode, also when
 * it was found in command mode. Nothing is written to the module.
 * The read runs in Task10 (CE_Wifi_Task10, every 160 ms), which then does not read UART0 as
 * Modbus; about 4 s. It runs to its end also when the screen closes meanwhile. The screen is
 * drawn by the refresh (Task08). Nothing goes to the SD card. */
#define WF_VAL      33                       /* a value, with its 0 */
#define WF_KEY      81                       /* a password field ("WPA2PSK,AES," and 63 characters), with its 0 */
#define WF_RX       112
#define WF_POLLS    12                       /* polls of 160 ms to wait for an answer: an answer that came
											  * later would be taken for the next one */
#define WF_REST     0x80                     /* CE_Wifi_Part: the rest of the value, commas included */

enum { WF_WSLK, WF_WANN, WF_WMODE, WF_WAP, WF_MID, WF_VER, WF_WAKEY, WF_WSKEY, WF_WEBU, WF_N };
static const char *const k_wfCmd[WF_N] = {
	"WSLK", "WANN", "WMODE", "WAP", "MID", "VER", "WAKEY", "WSKEY", "WEBU" };

enum { WFS_IDLE, WFS_PLUS, WFS_A, WFS_PROBE, WFS_QUERY, WFS_ENTM };
enum { WFR_NONE, WFR_OK, WFR_NOANSWER };

static char s_wfVal[WF_WAKEY][WF_VAL];
static char s_wfKey[WF_N - WF_WAKEY][WF_KEY];
static char s_wfRx[WF_RX + 1];
static uint8_t s_wfRxLen, s_wfStep, s_wfQ, s_wfSent, s_wfWait, s_wfResult, s_wfWasCmd, s_wfRetry, s_wfFail;
static volatile uint8_t s_wfReq;
static volatile uint32_t s_wfAliveTick;      /* OSTime of the request and of every step of a read (CE_Wifi_ReadBusy) */
static uint32_t s_wfLastPoll, s_wfPolls, s_wfDoneAt;
#define WF_ALIVE_TICKS (10UL * OS_TICKS_PER_SEC)   /* a read without a step for this long counts as not running */

static void CE_Wifi_Draw(void);

/* ---- Wi-Fi Link ("cut the cord", Community Extras -> Wi-Fi Module -> Wi-Fi Link) ----
 * A setting that ends all talk with the Wi-Fi module on UART0. What the module sends is read and
 * thrown away (only the time is noted, "Module heard ... ago"); nothing is answered and nothing is
 * sent, so the module (its app, the cloud) can neither read nor write the inverter nor start an
 * update over Wi-Fi. A serial update started over RS485 (registers 0x0438 / 0x0439), whose image
 * would come in on UART0, is dropped by Task06 (CE_Wifi_Cut). RS485 itself is not touched, nor the
 * SD card update. The module stays powered (no GPIO for its power or reset is known) and keeps
 * asking. Until CE_Init has read the setting the link counts as cut (WF_CUT_UNKNOWN), so a cut
 * link is not answered for a moment after power-on either. Behind the installer password.
 * Kept in the EEPROM (default: not cut):
 *   'C' 'E'  cut  0x40  0 0 0  0x40 + cut */
#define CE_WFCUT_ADDR  0x3E90
#define WF_CUT_UNKNOWN 2

/* ---- Updates by Wi-Fi (Community Extras -> Wi-Fi Module -> Updates by Wi-Fi) ----
 * Sofar's serial update (0x0438 = 1 controller / 2 DSPM / 3 DSPS, then 0x0439) can be started by a
 * Modbus write on either port, so from the app, the cloud or RS485; its image comes in on UART0 and
 * boot loader v2 erases the application first. Off (the default, also before CE_Init has read it):
 * Modbus_WriteHoldingReg refuses both registers with exception 7 and Task06 drops a pending update.
 * Off also refuses every request of the Wi-Fi module that changes something (CE_Wifi_Dispatch): the
 * app or the cloud could otherwise write any setting, function 0x13 even without a range check. RS485 is
 * not affected by that part. Behind the installer password. Kept in the EEPROM (default: off):
 *   'C' 'E'  on  0x41  0 0 0  0x41 + on */
#define CE_WFUPD_ADDR  0x3EC0

static uint8_t s_wfCut = WF_CUT_UNKNOWN;
static uint8_t s_wfUpd;                     /* 1 = updates and changes of settings by Wi-Fi allowed */
static uint8_t s_wfHeard;
static uint32_t s_wfHeardAt;

/* a one-byte switch record (Wi-Fi Link, Updates by Wi-Fi): 0 / 1, or 0 when no copy is valid */
static uint8_t CE_Switch_Load(uint16_t addr, uint8_t tag)
{
	uint8_t r[8];
	uint8_t k;

	for (k = 0; k < 2; k++)
		if (Eeprom_Read(r, addr + k * EE_MIRROR, 8) == 0 && r[0] == 'C' && r[1] == 'E'
			&& r[2] <= 1 && r[3] == tag && r[7] == tag + r[2])
			return r[2];
	return 0;
}

static void CE_Switch_Save(uint16_t addr, uint8_t tag, uint8_t on)
{
	uint8_t r[8] = { 'C', 'E', 0, 0, 0, 0, 0, 0 };

	r[2] = on;
	r[3] = tag;
	r[7] = tag + on;
	CE_Rec_Save(r, addr, 8);
}

static void CE_WfCut_Load(void) { s_wfCut = CE_Switch_Load(CE_WFCUT_ADDR, 0x40); }
static void CE_WfCut_Save(void) { CE_Switch_Save(CE_WFCUT_ADDR, 0x40, s_wfCut); }
static void CE_WfUpd_Load(void) { s_wfUpd = CE_Switch_Load(CE_WFUPD_ADDR, 0x41); }

/* 1 = Sofar's serial update may be started (registers 0x0438 / 0x0439) */
int CE_Wifi_UpdateAllowed(void)
{
	return s_wfUpd;
}

/* 1 = the module may ask this with Updates by Wi-Fi off. A list of what is allowed, so that a function or
 * register nobody thought of is refused:
 * - the functions that only read;
 * - 0x02, the clock (the module sets it from the network time);
 * - 0x10 with no register (Sofar's clock read) and 0x10 where every register is a passive-mode command
 *   (0x1211..0x122F, nothing stored; they act only while the work mode is Passive, the heartbeat 0x1211
 *   in any) or 0x1300 (read the battery modules). Not the two between them that are stored settings:
 *   0x1216, the remote timeout, and 0x1218, the battery type. */
static int CE_Wifi_ReadOnly(const uint8_t *rx)
{
	uint32_t reg, cnt;

	switch (rx[1])
	{
	case MBFN_READ_REGS:
	case MBFN_READ_INPUT_REGS:
	case MBFN_SET_CLOCK:
	case MBFN_35:
	case MBFN_GET_WATCHED_EVENTS:
	case MBFN_ENERGY_HISTORY:
	case MBFN_READ_SD_RECORD:
	case MBFN_BATTERY_DATA:
	case MBFN_BATTERY_MODULES:
	case MBFN_BATTERY_CLUSTERS:
		return 1;
	case MBFN_WRITE_REGS:
		reg = (uint32_t)rx[2] << 8 | rx[3];
		cnt = (uint32_t)rx[4] << 8 | rx[5];
		for (; cnt; cnt--, reg++)
			if (!(reg >= REG_PASSIVE_HEARTBEAT && reg <= REG_PASSIVE_CTRL_STATE
					&& reg != REG_PASSIVE_REMOTE_TIMEOUT && reg != REG_BATTERY_TYPE)
				&& reg != CE_REG_MOD_CMD)
				return 0;
		return 1;
	default:
		return 0;
	}
}

/* a refused request: exception 7, but no reply for a bad CRC or for Sofar's address 0x88 */
uint8_t CE_Wifi_Dispatch(uint8_t *rx, uint8_t n, uint8_t *tx)
{
	uint16_t crc;

	if (s_wfUpd || CE_Wifi_ReadOnly(rx))
		return Modbus_SlaveDispatchFull(rx, tx);
	if (rx[0] == MODBUS_ADDR_SOFAR || Modbus_CrcMismatch(rx, n))
		return 0;
	tx[0] = g_modbusAddr;
	tx[1] = rx[1] | MBFN_ERROR;
	tx[2] = MB_EX_LOCKED;
	crc = Modbus_CRC16(tx, 3);
	tx[3] = crc >> 8;
	tx[4] = crc;
	return 5;
}

/* 1 = the link to the Wi-Fi module is cut (or the setting not read yet) */
int CE_Wifi_Cut(void)
{
	return s_wfCut != 0;
}

/* Uart0_RxFrame: a Modbus request of the module was answered */
void CE_Wifi_PollSeen(void)
{
	s_wfLastPoll = OSTime;
	s_wfPolls++;
}

/* "AT+" s CR LF, or s alone */
static void CE_Wifi_Send(const char *s, uint8_t at)
{
	const char *q;

	for (q = at ? "AT+" : ""; *q; q++)
		Uart0_PutByte((uint8_t)*q);
	for (; *s; s++)
		Uart0_PutByte((uint8_t)*s);
	for (q = at ? "\r\n" : ""; *q; q++)
		Uart0_PutByte((uint8_t)*q);
}

static void CE_Wifi_RxClear(void)
{
	uint8_t c;

	while (Uart0_GetByte(&c) == 0)
		;
	s_wfRxLen = 0;
	s_wfRx[0] = 0;
	s_wfWait = 0;
}

static void CE_Wifi_RxRead(void)
{
	uint8_t c;

	while (Uart0_GetByte(&c) == 0)
		if (s_wfRxLen < WF_RX)
			s_wfRx[s_wfRxLen++] = (char)(c ? c : '.');
	s_wfRx[s_wfRxLen] = 0;
}

static const char *CE_Wifi_Find(const char *s, const char *what)
{
	const char *a, *b;

	for (; *s; s++)
	{
		for (a = s, b = what; *b && *a == *b; a++, b++)
			;
		if (!*b)
			return s;
	}
	return 0;
}

/* the answer so far: 0 = not complete, 1 = "+ok...", 2 = "+ERR..." (both ended by an empty line) */
static uint8_t CE_Wifi_Answer(void)
{
	const char *p = CE_Wifi_Find(s_wfRx, "+ok");
	uint8_t r = 1;

	if (!p)
	{
		p = CE_Wifi_Find(s_wfRx, "+ERR");
		r = 2;
	}
	if (!p || !CE_Wifi_Find(p, "\r\n\r\n"))
		return 0;
	return r;
}

/* the value of "+ok=value", "ERR" for an error, "" for no answer */
static void CE_Wifi_Store(uint8_t q)
{
	char *dst = q < WF_WAKEY ? s_wfVal[q] : s_wfKey[q - WF_WAKEY];
	uint8_t max = q < WF_WAKEY ? WF_VAL - 1 : WF_KEY - 1;
	const char *p = CE_Wifi_Find(s_wfRx, "+ok=");
	uint8_t n = 0, cut = 0xFF;

	if (p)
	{
		for (p += 4; *p && *p != '\r' && *p != '\n'; p++)
		{
			if (*p == '(')
				cut = n;                     /* n stops at max: a '(' after it cuts there */
			if (n < max)
				dst[n++] = *p;
		}
		if (q == WF_WSLK && cut != 0xFF)     /* "name(MAC)": the name, up to the last '(' (a name may hold one) */
			n = cut;
	}
	else if (CE_Wifi_Find(s_wfRx, "+ERR"))
	{
		dst[n++] = 'E';
		dst[n++] = 'R';
		dst[n++] = 'R';
	}
	dst[n] = 0;
}

/* 1 while a read runs or is asked for and has made progress within WF_ALIVE_TICKS (a read takes up to
 * about 30 s: WF_POLLS per step, retries). Bounded, so that a Task10 that never serves the request,
 * or a read left in a step (the factory test mode switched on in the middle), cannot hold the daily
 * restart for good. Also from the timer interrupt (DailyRestart_Held). */
static int CE_Wifi_ReadBusy(void)
{
	uint32_t tick = s_wfAliveTick;           /* before OSTime: a step meanwhile cannot wrap the age */

	return (s_wfStep != WFS_IDLE || s_wfReq) && OSTime - tick < WF_ALIVE_TICKS;
}

/* Task10, every 160 ms, before it reads UART0 as Modbus: 1 = this turn belongs to the read */
int CE_Wifi_Task10(void)
{
	uint8_t i, a;

	if (s_wfStep == WFS_IDLE && s_wfCut)       /* Wi-Fi Link cut: read, note, never answer */
	{
		uint8_t c;

		s_wfReq = 0;
		while (Uart0_GetByte(&c) == 0)
		{
			s_wfHeard = 1;
			s_wfHeardAt = OSTime;
		}
		g_uart0RxState = g_uart0RxTimeout = 0; /* a frame begun before the cut is not finished later */
		return 1;
	}
	if (s_wfStep == WFS_IDLE)
	{
		if (!s_wfReq)
			return 0;
		s_wfAliveTick = OSTime;              /* the read is taken (CE_Wifi_ReadBusy): before the step leaves IDLE */
		s_wfStep = WFS_PLUS;                 /* first: the screen never sees "not busy" in between */
		s_wfReq = 0;
		for (i = 0; i < WF_WAKEY; i++)
			s_wfVal[i][0] = 0;
		for (i = 0; i < WF_N - WF_WAKEY; i++)
			s_wfKey[i][0] = 0;
		s_wfWasCmd = s_wfRetry = s_wfFail = 0;
		CE_Wifi_RxClear();
		CE_Wifi_Send("+++", 0);
		return 1;
	}
	s_wfAliveTick = OSTime;                  /* the read goes on (CE_Wifi_ReadBusy) */
	CE_Wifi_RxRead();
	s_wfWait++;
	switch (s_wfStep)
	{
	case WFS_PLUS:                           /* "+++" sent: "a" comes back in pass-through mode */
		/* the last byte: a Modbus request of the module may hold this byte too */
		if (s_wfRxLen && s_wfRx[s_wfRxLen - 1] == 'a')
		{
			CE_Wifi_RxClear();
			CE_Wifi_Send("a", 0);
			s_wfStep = WFS_A;
		}
		else if (s_wfWait > WF_POLLS)
		{
			CE_Wifi_RxClear();               /* perhaps in command mode already */
			CE_Wifi_Send("", 1);
			s_wfStep = WFS_PROBE;
		}
		break;
	case WFS_A:
	case WFS_PROBE:
		a = CE_Wifi_Answer();
		if (a || CE_Wifi_Find(s_wfRx, "+ok"))
		{
			s_wfWasCmd = s_wfStep == WFS_PROBE;
			s_wfQ = 0;
			s_wfSent = 0;
			s_wfStep = WFS_QUERY;
		}
		else if (s_wfWait > WF_POLLS && s_wfStep == WFS_A)
		{
			/* "a" came, "+ok" not: the module may be in command mode now. Send it back. */
			s_wfFail = 1;
			CE_Wifi_RxClear();
			CE_Wifi_Send("ENTM", 1);
			s_wfStep = WFS_ENTM;
		}
		else if (s_wfWait > WF_POLLS)
		{
			s_wfResult = WFR_NOANSWER;       /* "AT+" unanswered: not in command mode */
			s_wfStep = WFS_IDLE;
		}
		break;
	case WFS_QUERY:
		if (!s_wfSent)
		{
			CE_Wifi_RxClear();
			CE_Wifi_Send(k_wfCmd[s_wfQ], 1);
			s_wfSent = 1;
			break;
		}
		if (!CE_Wifi_Answer() && s_wfWait <= WF_POLLS)
			break;
		CE_Wifi_Store(s_wfQ);
		s_wfSent = 0;
		if (++s_wfQ == WF_N)
		{
			CE_Wifi_RxClear();
			CE_Wifi_Send("ENTM", 1);         /* always: back to the normal mode */
			s_wfStep = WFS_ENTM;
		}
		break;
	default:                                 /* WFS_ENTM */
		a = CE_Wifi_Answer();
		if (!a && s_wfWait <= WF_POLLS)
			break;
		CE_Wifi_RxClear();
		if (!a && !s_wfRetry)                /* not confirmed: once more */
		{
			s_wfRetry = 1;
			CE_Wifi_Send("ENTM", 1);
			break;
		}
		s_wfResult = s_wfFail ? WFR_NOANSWER : WFR_OK;
		s_wfDoneAt = OSTime;
		s_wfStep = WFS_IDLE;
		break;
	}
	return 1;
}

/* a character the display can draw (the font of LCD_DrawText) */
static int CE_Wifi_Drawable(char c)
{
	return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' '
	       || c == '!' || c == '"' || c == '%' || c == '\'' || c == '(' || c == ')' || c == '*'
	       || c == ',' || c == '-' || c == '.' || c == ':' || c == '?';
}

/* part k (0..) of a comma-separated value, with WF_REST everything from part k on (a password
 * may hold commas); characters the display has not as <hex>; at most max characters out,
 * 1 = there was more */
static int CE_Wifi_Part(char **pp, const char *v, uint8_t k, uint8_t max)
{
	char *p = *pp, *end = *pp + max;
	char stop = k & WF_REST ? 0 : ',';

	for (k &= 0x7F; *v && k; v++)
		if (*v == ',')
			k--;
	for (; *v && *v != stop; v++)
	{
		uint8_t c = (uint8_t)*v;

		if (CE_Wifi_Drawable(*v))
		{
			if (p + 1 > end)
				break;
			*p++ = *v;
		}
		else
		{
			if (p + 4 > end)
				break;
			*p++ = '<';
			*p++ = "0123456789ABCDEF"[c >> 4];
			*p++ = "0123456789ABCDEF"[c & 15];
			*p++ = '>';
		}
	}
	*pp = p;
	return *v && *v != stop;
}

/* label, part k of a value ("--" when there is none) */
static void CE_Wifi_Row(uint8_t row, const char *label, uint8_t q, uint8_t part)
{
	char line[48];
	char *p = CE_Pad(line, CE_Str(line, label), 10);

	if (CE_Wifi_Find(s_wfVal[q], "ERR") != s_wfVal[q])
		CE_Wifi_Part(&p, s_wfVal[q], part, PYL_COLS - 10);
	if (p == line + 10)                      /* no answer, an error, or not the expected form */
		p = CE_Str(p, "--");
	CE_Line(row, line, p);
}

/* the rows, in the order of the screen: label, value, part of it */
static const struct { char label[10]; uint8_t q, part; } k_wfRows[] = {
	{ "Router", WF_WSLK, 0 },                /* "Disconnected" or the name (CE_Wifi_Store) */
	{ "IP", WF_WANN, 1 },                    /* "DHCP,ip,mask,gateway" */
	{ "Mode", WF_WMODE, 0 },                 /* STA, AP, APSTA */
	{ "Own AP", WF_WAP, 1 },                 /* "11BGN,name,channel" */
	{ "Module ID", WF_MID, 0 },
	{ "Firmware", WF_VER, 0 },
};

static void CE_Wifi_Draw(void)
{
	char line[48];
	char val[24];
	char *p;
	uint8_t r;
	uint8_t busy = s_wfStep != WFS_IDLE || s_wfReq;

	/* "Wi-Fi        seen 5 s ago", right-aligned: the last Modbus request of the module that was
	 * answered; for 10 s after a read that found the module in command mode, that it was fixed */
	if (s_wfWasCmd && !busy && OSTime - s_wfDoneAt < 10UL * OS_TICKS_PER_SEC)
		p = CE_Str(val, "command mode fixed");
	else if (s_wfPolls == 0)
		p = CE_Str(val, "not seen");
	else
		p = CE_Str(CE_Dec(CE_Str(val, "seen "), (int32_t)((OSTime - s_wfLastPoll) / OS_TICKS_PER_SEC), 0), " s ago");
	*p = 0;
	p = CE_Str(CE_Pad(line, CE_Str(line, "Wi-Fi"), (uint8_t)(PYL_COLS - (p - val))), val);
	CE_Line(0, line, p);
	for (r = 0; r < 6; r++)
		if (busy || s_wfResult != WFR_OK || s_wfCut)
			CE_Line(r + 1, line, CE_Str(line, r != 2 ? "" : s_wfCut && !busy ? "Wi-Fi link is cut"
			                                     : (g_dspParam39.b[0] & DSPPARAM39_TEST_MODE) ? "Not in the test mode"
			                                     : busy ? "Reading the module ..."
			                                     : s_wfResult == WFR_NOANSWER ? "The module does not answer" : ""));
		else
			CE_Wifi_Row(r + 1, k_wfRows[r].label, k_wfRows[r].q, k_wfRows[r].part);
	/* only the keys that do something: no read in the test mode, the passwords only after a good read */
	CE_Line(8, line, CE_Str(line, busy || s_wfCut ? ""
	                              : (g_dspParam39.b[0] & DSPPARAM39_TEST_MODE) ? (s_wfResult == WFR_OK ? "Down: passwords" : "")
	                              : s_wfResult == WFR_OK ? "OK: read  Down: passwords" : "OK: read"));
}

static void CE_WifiMenu(void);

static void CE_Wifi_Back(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);
	g_uiPeriodicFn = 0;                      /* a read that runs goes on to its end */
	NAV_POP_SEL();
	CE_WifiMenu();
}

static void CE_Wifi_Keys(void);
static void CE_Wifi_Page(void);

/* ask for a read; not in the factory test mode (DSP parameter 0x39 bit 7), where Task10 uses
 * UART0 for its own test and would never run it */
static void CE_Wifi_Ask(void)
{
	if (s_wfStep == WFS_IDLE && !(g_dspParam39.b[0] & DSPPARAM39_TEST_MODE) && !s_wfCut)
	{
		s_wfAliveTick = OSTime;              /* first: the timer interrupt (CE_Wifi_ReadBusy) reads both */
		s_wfReq = 1;
	}
}

static void CE_Wifi_Ok(void)
{
	CE_Wifi_Ask();
	SYSF_B2_SET(SYSF_B2_REDRAW, 1);
}

/* Down / Up: the passwords, behind the installer password */
static void CE_Wifi_Pwd(void)
{
	if (s_wfStep != WFS_IDLE || s_wfReq || s_wfResult != WFR_OK || s_wfCut)
		return;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);
	g_uiPeriodicFn = 0;
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(CE_Wifi_Page);
	g_menuSel = g_menuLast = 0;
	Msg_InputPassword();
	g_pwdCancelScreen = Menu_Back;
	g_pwdOkScreen = CE_Wifi_Keys;
	Menu_Password();
}

/* the screen, without a new entry on the selection stack (also Menu_Back from the passwords) */
static void CE_Wifi_Page(void)
{
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CE_Wifi_Back;
	g_menu[0].ok = CE_Wifi_Ok;
	g_menu[0].down = g_menu[0].up = CE_Wifi_Pwd;
	LCD_Clear();
	g_uiPeriodicFn = CE_Wifi_Draw;
	SysFlags_B2Write(SYSF_B2_LIVE_SCREEN | SYSF_B2_REDRAW, SYSF_B2_LIVE_SCREEN | SYSF_B2_REDRAW);
}

static void CE_Wifi_Show(void)
{
	NAV_PUSH_SEL();
	CE_Wifi_Ask();                           /* read when the screen opens */
	CE_Wifi_Page();
}

/* a password from part k on over `lines` lines from row on ("--": none, ".." at the end: longer) */
static void CE_Wifi_KeyRows(uint8_t row, const char *v, uint8_t part, uint8_t lines)
{
	char buf[3 * (PYL_COLS - 2) + 4];
	char line[48];
	char *p = buf;
	uint8_t n, i, k;

	if (CE_Wifi_Find(v, "ERR") != v && CE_Wifi_Part(&p, v, part | WF_REST, lines * (PYL_COLS - 2) - 2))
		p = CE_Str(p, "..");
	if (p == buf)
		p = CE_Str(p, "--");
	n = (uint8_t)(p - buf);
	for (i = 0; i < lines; i++)
	{
		p = CE_Str(line, "  ");
		for (k = i * (PYL_COLS - 2); k < n && k < (i + 1) * (PYL_COLS - 2); k++)
			*p++ = buf[k];
		CE_Line(row + i, line, p);
	}
}

/* "WPA2PSK,AES,key"; "OPEN,NONE" has no key */
static uint8_t CE_Wifi_KeyPart(const char *v)
{
	return CE_Wifi_Find(v, "OPEN") == v ? 0 : 2;
}

static void CE_Wifi_Keys(void)
{
	char line[48];
	char *p;
	const char *ap = s_wfKey[WF_WAKEY - WF_WAKEY];
	const char *st = s_wfKey[WF_WSKEY - WF_WAKEY];
	const char *web = s_wfKey[WF_WEBU - WF_WAKEY];

	g_menuSel = g_menuLast = 0;
	g_menu[0].back = g_menu[0].ok = Menu_Back;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
	LCD_Clear();
	CE_Line(0, line, CE_Str(line, "Wi-Fi: own AP password"));
	CE_Wifi_KeyRows(1, ap, CE_Wifi_KeyPart(ap), 2);
	CE_Line(3, line, CE_Str(line, "Router password"));
	CE_Wifi_KeyRows(4, st, CE_Wifi_KeyPart(st), 3);   /* 63 characters fit */
	p = CE_Str(line, "Web page login: ");    /* "user,password" */
	CE_Wifi_Part(&p, web, 0, PYL_COLS - 16);
	CE_Line(7, line, p);
	CE_Wifi_KeyRows(8, web, 1, 1);
}

/* -- Wi-Fi Module: Module Details, and Wi-Fi Link behind the password -- */

static void CE_WfLink(void);

static void CE_WfLink_Toggle(void)
{
	char line[PYL_COLS + 1];

	if (!s_wfCut && (s_wfStep != WFS_IDLE || s_wfReq))
	{
		/* a Module Details read is running (it goes on after its screen is closed): it would send
		 * its remaining queries after the cut, so the cut waits for its end (4 s, 20 s at most) */
		CE_WfLink();
		CE_Line(8, line, CE_Str(line, "Reading the module: wait"));
		return;
	}
	s_wfCut = !s_wfCut;                      /* Task10 acts on it with its next turn (160 ms) */
	s_wfHeard = 0;                           /* "Module heard": since this cut */
	CE_WfCut_Save();
	CE_WfLink();
}

static void CE_WfLink(void)
{
	static const CeItem_t itemsOn[] = { { "Cut the Link", CE_WfLink_Toggle } };
	static const CeItem_t itemsCut[] = { { "Restore the Link", CE_WfLink_Toggle } };
	char line[PYL_COLS + 1];

	CE_List_Show(CE_WfLink, s_wfCut ? itemsCut : itemsOn, 1, Menu_Back);
	CE_Line(3, line, CE_Str(line, s_wfCut ? "Wi-Fi link is CUT" : "Wi-Fi link is ON"));
	if (!s_wfCut)
	{
		CE_Line(5, line, CE_Str(line, "The inverter answers the"));
		CE_Line(6, line, CE_Str(line, "Wi-Fi module: app, cloud."));
		CE_Line(7, line, CE_Str(line, "Updates: own menu entry."));
		return;
	}
	CE_Line(5, line, CE_Str(line, "The inverter ignores the"));
	CE_Line(6, line, CE_Str(line, "Wi-Fi module: no app, no"));
	CE_Line(7, line, CE_Str(line, "cloud, no update by Wi-Fi"));
	if (!s_wfHeard)
		CE_Line(8, line, CE_Str(line, "Module not heard"));
	else
		CE_Line(8, line, CE_Str(CE_Dec(CE_Str(line, "Module heard "), (int32_t)((OSTime - s_wfHeardAt) / OS_TICKS_PER_SEC), 0), " s ago"));
}

static void CE_WfLink_AfterPassword(void)
{
	g_menuSel = 0;
	CE_WfLink();
}

static void CE_WfLink_Open(void) { CE_PylMenu_Password(CE_WfLink_AfterPassword); }

static void CE_WfUpd(void);

static void CE_WfUpd_Toggle(void)
{
	s_wfUpd = !s_wfUpd;
	CE_Switch_Save(CE_WFUPD_ADDR, 0x41, s_wfUpd);
	CE_WfUpd();
}

static void CE_WfUpd(void)
{
	static const CeItem_t itemsOff[] = { { "Allow updates", CE_WfUpd_Toggle } };
	static const CeItem_t itemsOn[] = { { "Block updates", CE_WfUpd_Toggle } };
	static const char *const textOff[] = {
		"App and cloud can read,", "but not change settings.", "No firmware update by", "Wi-Fi or RS485: use SD." };
	static const char *const textOn[] = {
		"App and cloud can change", "settings and, as RS485,", "start a firmware update", "(never tested)." };
	char line[PYL_COLS + 1];
	uint8_t i;

	CE_List_Show(CE_WfUpd, s_wfUpd ? itemsOn : itemsOff, 1, Menu_Back);
	CE_Line(2, line, CE_Str(line, s_wfUpd ? "Updates by Wi-Fi are ON" : "Updates by Wi-Fi are OFF"));
	for (i = 0; i < 4; i++)
		CE_Line(4 + i, line, CE_Str(line, (s_wfUpd ? textOn : textOff)[i]));
	if (s_wfCut)
		CE_Line(8, line, CE_Str(line, s_wfUpd ? "Link cut: blocked anyway" : "Wi-Fi Link is cut too"));
}

static void CE_WfUpd_AfterPassword(void)
{
	g_menuSel = 0;
	CE_WfUpd();
}

static void CE_WfUpd_Open(void) { CE_PylMenu_Password(CE_WfUpd_AfterPassword); }

static void CE_WifiMenu_Back(void)
{
	NAV_POP_SEL();
	CE_Extras();
}

static void CE_WifiMenu(void)
{
	static CeItem_t items[] = {
		{ "Module Details", CE_Wifi_Show },
		{ 0, CE_WfLink_Open },
		{ 0, CE_WfUpd_Open },
	};

	items[1].text = s_wfCut ? "Wi-Fi Link: Cut" : "Wi-Fi Link: On";
	items[2].text = s_wfUpd ? "Updates by Wi-Fi: On" : "Updates by Wi-Fi: Off";
	CE_List_Show(CE_WifiMenu, items, 3, CE_WifiMenu_Back);
}

static void CE_WifiMenu_Open(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	CE_WifiMenu();
}

/* ---- Community Extras ---- */

static void CE_Extras_Back(void)
{
	NAV_POP_SEL();
	Menu_Main();
}

static void CE_Extras(void)
{
	static const CeItem_t items[] = {
		{ "Pause Battery Current", CE_PauseMenu_Open },
		{ "Easy Password Entry", CE_PwdMenu_Open },
		{ "Pylontech Batteries", CE_PylMenu_Open },
		{ "SD Card Event Log", CE_EvLogMenu_Open },
		{ "CAN 0x305 Values", CE_Can305Menu_Open },
#ifdef CE_CAN_MONITOR
		{ "CAN Monitor", CE_Can_Show },
#endif
		{ "Wi-Fi Module", CE_WifiMenu_Open },
		{ "System Information", CE_BuildInfo },
		{ "Reboot Device", CE_Reboot_Ask },
	};

	CE_List_Show(CE_Extras, items, sizeof items / sizeof items[0], CE_Extras_Back);
}

/* ---- wrap-around in the lists of the original ---- */

/* The list key handlers that wrap around (CE_WRAP_TO_LAST / CE_WRAP_TO_FIRST in their source) */

static const Fn_t k_wrapHandlers[] = {
	EventListMenu_UpDown, WorkModeMenu_UpDown, TwoLineMenu_UpDown, AutoTestMenu_UpDown,
	StartParams_UpDown, LanguageList_UpDown, TextList_UpDown, CommMenu_UpDown,
	TextList_UpDownPage, TextList_UpDownClear, MenuList_UpDown, Ctrl81S1_UpDown,
	Menu_ListUpDown, MainMenu_UpDown,
};

/* Called by Task06 before it runs the handler of a key. Most lists of the original give
 * their first line Menu_Nop for Up and their last line Menu_Nop for Down. When such a key
 * arrives and the list uses one of the handlers above, run that handler instead (it is the one
 * the line has for the other direction) and report the key as done. */
int CE_MenuEdgeKey(uint8_t sel)
{
	Fn_t h;
	unsigned i;

	if (g_menuLast == 0 || g_menuLast > MENU_LINES - 1)
		return 0;
	if (g_key == KEY_UP && sel == 0 && g_menu[sel].up == Menu_Nop)
		h = g_menu[sel].down;
	else if (g_key == KEY_DOWN && sel == g_menuLast && g_menu[sel].down == Menu_Nop)
		h = g_menu[sel].up;
	else
		return 0;
	for (i = 0; i < sizeof k_wrapHandlers / sizeof k_wrapHandlers[0]; i++)
		if (h == k_wrapHandlers[i])
		{
			h();
			return 1;
		}
	return 0;
}
