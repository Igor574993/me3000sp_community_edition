/* include/me3k/sys_flags.h - g_sysFlags (RAM 0x2007C148): flags of the DSP link, the screens, the
 * setup wizard and the energy manager. Who sets and who reads every member: docs/sys_flags.md.
 *
 * Like g_stateFlags (me3k/state_flags.h): a flag byte is a union of .byte and its bits
 * (g_sysFlags.b2.inWizard); a bit without a known use is fN (bit N of its byte); .w is all four
 * bytes. tools/stateflags.py checks this declaration against docs/sys_flags.md. */
#ifndef ME3K_SYS_FLAGS_H
#define ME3K_SYS_FLAGS_H

#include <stdint.h>

typedef union {
	uint32_t w;                             /* all four bytes (Settings_LoadAll clears them) */
	struct {
		union {                             /* +0: the DSP link, home screen, SD card */
			uint8_t byte;
			struct {
				uint8_t busy : 1;           /* a request to the DSPs is running (internal link) */
				uint8_t menuIdle : 1;       /* the menu was idle once: the next idle time-out goes home */
				uint8_t dspReplied : 1;     /* the last request to the DSPs got its answer */
				uint8_t dspAlive : 1;       /* the DSPs answered within the last 10 s */
				uint8_t dspSeen : 1;        /* the DSPs answered; cleared after 0xFD20 s without */
				uint8_t dspReady : 1;       /* the link to the DSPs is up (set by the start-up handshake,
				                             * cleared when it is lost) */
				uint8_t sdOk : 1;           /* the SD card is mounted and its folder opened */
				uint8_t inHome : 1;         /* the home screen is shown */
			};
		} b0;
		union {                             /* +1: log, DSP requests, BMS */
			uint8_t byte;
			struct {
				uint8_t logPending : 1;     /* an event log line waits to be written to the SD card */
				uint8_t logFailed : 1;      /* writing it failed */
				uint8_t f2 : 1;
				uint8_t dspNewDay : 1;      /* the next exchange sends the next day of the month */
				uint8_t addrChanged : 1;    /* the Modbus address was changed */
				uint8_t reqDone : 1;        /* the running DSP request has ended (answered or given up) */
				uint8_t bmsCommOk : 1;      /* the BMS talks (sent to the DSPs in every exchange) */
				uint8_t f7 : 1;
			};
		} b1;
		union {                             /* +2: screens, wizard, energy manager */
			uint8_t byte;
			struct {
				uint8_t f0 : 1;
				uint8_t liveScreen : 1;     /* a self-refreshing screen is open: Task08 calls
				                             * g_uiPeriodicFn (or Home_Draw) every second */
				uint8_t f2 : 1;
				uint8_t inWizard : 1;       /* the setup wizard runs (until the country is confirmed) */
				uint8_t energyPage : 1;     /* the Energy Statistic page is open */
				uint8_t forcedCharge : 1;   /* the DSPs charge with g_dspChargePowerW (low battery,
				                             * timing charge window, auto test); passive commands busy */
				uint8_t dischargeBlocked : 1; /* no discharge (low SOC, BMS, timing mode) */
				uint8_t redraw : 1;         /* Task08: redraw the open screen once */
			};
		} b2;
		union {                             /* +3 */
			uint8_t byte;
			struct {
				uint8_t inWorkMode : 1;     /* the Work Mode menu is open: Modbus writes to
				                             * 0x1200..0x1210 are refused */
				uint8_t f1 : 1;
				uint8_t f2 : 1;
				uint8_t f3 : 1;
				uint8_t f4 : 1;
				uint8_t f5 : 1;
				uint8_t f6 : 1;
				uint8_t f7 : 1;
			};
		} b3;
	};
} SysFlags_t;

extern SysFlags_t g_sysFlags;   /* 0x2007C148 */

/* A fresh read, for code that waits for another task or an interrupt to change the flags:
 * SYS_FLAGS_NOW.b0.byte & SYSF_B0_BUSY (b0.busy) reads the byte every time. Read whole bytes this way;
 * a volatile bit-field read (SYS_FLAGS_NOW.b0.busy) is compiled differently. */
#define SYS_FLAGS_NOW   (*(volatile SysFlags_t *)&g_sysFlags)

/* the bits: for those whole-byte reads and as the masks of SYSF_Bn_SET / SysFlags_Write */
enum {
	SYSF_B0_BUSY              = 0x01,   /* b0.busy */
	SYSF_B0_MENU_IDLE         = 0x02,   /* b0.menuIdle */
	SYSF_B0_DSP_REPLIED       = 0x04,   /* b0.dspReplied */
	SYSF_B0_DSP_ALIVE         = 0x08,   /* b0.dspAlive */
	SYSF_B0_DSP_SEEN          = 0x10,   /* b0.dspSeen */
	SYSF_B0_DSP_READY         = 0x20,   /* b0.dspReady */
	SYSF_B0_SD_OK             = 0x40,   /* b0.sdOk */
	SYSF_B0_IN_HOME           = 0x80,   /* b0.inHome */
	SYSF_B1_LOG_PENDING       = 0x01,   /* b1.logPending */
	SYSF_B1_LOG_FAILED        = 0x02,   /* b1.logFailed */
	SYSF_B1_DSP_NEW_DAY       = 0x08,   /* b1.dspNewDay */
	SYSF_B1_ADDR_CHANGED      = 0x10,   /* b1.addrChanged */
	SYSF_B1_REQ_DONE          = 0x20,   /* b1.reqDone */
	SYSF_B1_BMS_COMM_OK       = 0x40,   /* b1.bmsCommOk */
	SYSF_B2_LIVE_SCREEN       = 0x02,   /* b2.liveScreen */
	SYSF_B2_IN_WIZARD         = 0x08,   /* b2.inWizard */
	SYSF_B2_ENERGY_PAGE       = 0x10,   /* b2.energyPage */
	SYSF_B2_FORCED_CHARGE     = 0x20,   /* b2.forcedCharge */
	SYSF_B2_DISCHARGE_BLOCKED = 0x40,   /* b2.dischargeBlocked */
	SYSF_B2_REDRAW            = 0x80,   /* b2.redraw */
	SYSF_B2_ENERGY_BITS       = 0x60,   /* forcedCharge + dischargeBlocked, written together */
	SYSF_B3_IN_WORK_MODE      = 0x01    /* b3.inWorkMode */
};

/* Every byte has writers in several tasks (b0: Task05 .. Task10 - the task that holds the DSP link,
 * Task09 every second, Task06, 07, 08, 10 for requests; the screens; Task08's DSP watch; the card
 * mount -; b1: Task06 .. Task10; b2: Task06 .. Task10; b3: Task06 only, locked all the same), and a
 * bit write is a load, change, store of the byte: a task
 * preempted in between would store the old byte back (b0: a lost busy = 0 refuses every DSP request
 * until the link watchdog restarts the device). So every task writes them through these (an OS
 * critical section, which nests, also inside g_mtxInternalLink; gcc/port/ce_menu.c): in byte idx
 * (0..3) the bits of mask become those of bits. Also used before OSStart (InfoRegs_LoadStartValues:
 * the SVC works there). Plain writes left, listed in tools/stateflags.py: LinkWatchdog_Check (TIMER3:
 * a task's critical section masks it, so it never cuts into a locked write; the jump to the image
 * follows), main (before OSStart) and the two clears of the whole block in Settings_LoadAll (Task06
 * at its start, one store each, as in Sofar's original). What is set before them is wiped: sdOk
 * (Task05's mount; nothing reads it), reqDone (cleared again before every request), the values of
 * main / InfoRegs_LoadStartValues (inWizard is set again right after); normally only Task05 runs
 * before them, after an EEPROM or RTC read error (a retry waits) the lower tasks may run first. */
/* SYSF_SET evaluates MASK twice: pass a constant. */
void SysFlags_Write(uint8_t idx, uint8_t mask, uint8_t bits);
#define SysFlags_B2Write(MASK, BITS)   SysFlags_Write(2, (MASK), (BITS))
#define SYSF_SET(IDX, MASK, ON)        SysFlags_Write((IDX), (MASK), (ON) ? (MASK) : 0)
#define SYSF_B0_SET(MASK, ON)          SYSF_SET(0, (MASK), (ON))
#define SYSF_B1_SET(MASK, ON)          SYSF_SET(1, (MASK), (ON))
#define SYSF_B2_SET(MASK, ON)          SYSF_SET(2, (MASK), (ON))
#define SYSF_B3_SET(MASK, ON)          SYSF_SET(3, (MASK), (ON))

#endif
