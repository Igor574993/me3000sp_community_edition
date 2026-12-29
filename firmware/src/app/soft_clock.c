/* 0x4B4CC - software clock tick: b0.f0..f2 form a divide-by-8 counter (one second), then the BCD
 * clock (g_clockBcd) counts seconds, minutes, hours and the weekday; b1 bits flag what
 * rolled over (for the tasks), the day roll-over also restarts the daily energy counters. */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/energy.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/os.h"

void SoftClock_Tick(void)
{
	if (g_stateFlags.b1.tick) {
		g_stateFlags.b1.tick = 0;
		g_stateFlags.b0.div0 = !g_stateFlags.b0.div0;
		if (g_stateFlags.b0.div0 == 0) {
			g_stateFlags.b1.half = 1;
			g_stateFlags.b0.div1 = !g_stateFlags.b0.div1;
			if (g_stateFlags.b0.div1 == 0) {
				g_stateFlags.b1.sec = 1;
				g_stateFlags.b0.div2 = !g_stateFlags.b0.div2;
				Bcd_IncN(&g_clockBcd.sec, 1);
				OSSemPost(g_semTask09);
				if (g_clockBcd.sec >= 0x60) {
					g_stateFlags.b1.min = 1;
					g_clockBcd.sec = 0;
					Bcd_IncN(&g_clockBcd.min, 1);
					if (g_clockBcd.min >= 0x60) {
						g_stateFlags.b1.hour = 1;
						g_clockBcd.min = 0;
						Bcd_IncN(&g_clockBcd.hour, 1);
						if (g_clockBcd.hour >= 0x24) {
							g_stateFlags.b1.day = 1;
							g_clockBcd.hour = 0;
							Bcd_IncN(&g_clockBcd.wday, 1);
							g_invStatus.pvToday = 0;
							/* CE_MODIFIED: only the values in RAM here; Task09_Calendar saves them. The original called
							 * PvEnergyTotalBase_Save, EnergyTotalBBase_Save and EnergyTotalCBase_Save right here, in the
							 * TIMER3 interrupt, where the lock of the EEPROM bus (g_mtx0) does not work: a task's EEPROM
							 * transfer at that moment was cut, and bytes could land at a wrong address */
							g_pvEnergyTotalBase = g_pvEnergyTotal;
							g_energyTotalBBase = g_energyTotalB;
							g_energyTotalCBase = g_energyTotalC;
							if (g_clockBcd.wday >= 8) {
								g_clockBcd.wday = 1;
								g_stateFlags.b2.week = 1;
							}
						}
					}
				}
			}
		}
	}
}

/* 0x38C04 - Task09: woken every second by the soft clock; runs the per-second jobs and the
 * minute / hour / day / week / month / year roll-overs (date counting, energy statistics) */
void Task09_Calendar(void *pdata)
{
	uint8_t err;
	uint32_t timeout;
	uint8_t newDay = 0;   /* CE_MODIFIED: a day began in this pass (the stamp at its end) */
	uint8_t owedMon = 0, owedYear = 0;   /* CE_MODIFIED: the start's month / year catch-up is still owed */

	pdata = pdata;
	g_semTask09 = OSSemCreate(0);
	timeout = 0;
	while (1)
	{
		OSSemPend(g_semTask09, timeout, &err);
		g_taskAlive[TASKALIVE_CLOCK]++;
		if (g_stateFlags.b1.day) {
			SF_SET(b1, day, 0);   /* CE_MODIFIED: SF_SET */
			newDay = 1;
			/* CE_MODIFIED: before the first DSP exchange after a start (linkStarted) the stamp may still
			 * hold a month / year the exchange has to catch up (ilink_exchange.c); stamping the new date
			 * at the end of this pass would cancel it (DSPs silent through a midnight after the start) */
			if (!g_stateFlags.b5.linkStarted) {
				if (g_lastDateStamp[5] != g_clockBcd.month)
					owedMon = 1;
				if (g_lastDateStamp[6] != g_clockBcd.year)
					owedYear = 1;
			} else
				owedMon = owedYear = 0;
			Energy_Update();
			Bcd_IncN(&g_clockBcd.day, 1);
			if (Bcd_DaysInMonth(g_clockBcd.year, g_clockBcd.month) < g_clockBcd.day) {
				SF_SET(b1, month, 1);   /* CE_MODIFIED: SF_SET */
				owedMon = 0;            /* CE_MODIFIED: this pass begins the month itself */
				g_clockBcd.day = 1;
				Bcd_IncN(&g_clockBcd.month, 1);
				if (g_clockBcd.month >= 0x13) {
					SF_SET(b1, year, 1);   /* CE_MODIFIED: SF_SET */
					g_clockBcd.month = 1;
					Bcd_IncN(&g_clockBcd.year, 1);
				}
			}
			/* CE_MODIFIED: the date of the day that begins, with the month's end carried. Energy_Update's own
			 * stamp is the old date + 1 ("32 Jan"): not today, so at a month end EnergyStats_RollOver (task09.c)
			 * booked the DSPs' counters of the last start again, on the total, the week and (not at New Year)
			 * the year. */
			g_energyStatsDate = (uint32_t)g_clockBcd.year << 24 | g_clockBcd.month << 16 | g_clockBcd.wday << 8 | g_clockBcd.day;
			/* CE_MODIFIED: these three were in the interrupt (SoftClock_Tick). After the date has moved on: until
			 * then the clock says 00:00 of the old date, and that should not last longer than before */
			PvEnergyTotalBase_Save();
			EnergyTotalBBase_Save();
			EnergyTotalCBase_Save();
		}
		if (g_stateFlags.b1.sec) {
			SF_SET(b1, sec, 0);   /* CE_MODIFIED: SF_SET */
			Task09_PeriodicJobs();
		}
		if (g_stateFlags.b1.min) {
			SF_SET(b1, min, 0);   /* CE_MODIFIED: SF_SET */
			Task09_MinuteJobs();
		}
		if (g_stateFlags.b1.hour) {
			SF_SET(b1, hour, 0);   /* CE_MODIFIED: SF_SET */
			SoftClock_HourHook();
		}
		if (g_stateFlags.b2.week) {
			SF_SET(b2, week, 0);   /* CE_MODIFIED: SF_SET */
			EnergyStats_ResetBlk1();
		}
		if (g_stateFlags.b1.month) {
			SF_SET(b1, month, 0);   /* CE_MODIFIED: SF_SET */
			EnergyStats_ResetBlk2();
		}
		if (g_stateFlags.b1.year) {
			SF_SET(b1, year, 0);   /* CE_MODIFIED: SF_SET */
			EnergyStats_NewYear();
		}
		/* CE_MODIFIED: the new day, month and year are done: stamp the new date. Energy_Update stamped
		 * the day that ended (and only with the DSPs alive), so the first start of the new day saw the
		 * month / year change in the stamp and did it again (ilink_exchange.c): on 1 January the yearly
		 * history moved back a second year (last year 0, its total under the year before). A start before
		 * this point (controller off at midnight, or a restart in between) still catches up once; while
		 * that catch-up is owed (no exchange yet) the old stamp stays for it. */
		if (newDay) {
			newDay = 0;
			if (g_stateFlags.b5.linkStarted || !(owedMon || owedYear))
				LastDateStamp_SetNow();
		}
	}
}
