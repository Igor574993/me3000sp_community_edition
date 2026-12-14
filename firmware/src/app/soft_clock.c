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
							g_pvEnergyTotalBase = g_pvEnergyTotal;
							PvEnergyTotalBase_Save();
							g_energyTotalBBase = g_energyTotalB;
							EnergyTotalBBase_Save();
							g_energyTotalCBase = g_energyTotalC;
							EnergyTotalCBase_Save();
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

	pdata = pdata;
	g_semTask09 = OSSemCreate(0);
	timeout = 0;
	while (1)
	{
		OSSemPend(g_semTask09, timeout, &err);
		g_taskAlive[3]++;
		if (g_stateFlags.b1.day) {
			g_stateFlags.b1.day = 0;
			Energy_Update();
			Bcd_IncN(&g_clockBcd.day, 1);
			if (Bcd_DaysInMonth(g_clockBcd.year, g_clockBcd.month) < g_clockBcd.day) {
				g_stateFlags.b1.month = 1;
				g_clockBcd.day = 1;
				Bcd_IncN(&g_clockBcd.month, 1);
				if (g_clockBcd.month >= 0x13) {
					g_stateFlags.b1.year = 1;
					g_clockBcd.month = 1;
					Bcd_IncN(&g_clockBcd.year, 1);
				}
			}
		}
		if (g_stateFlags.b1.sec) {
			g_stateFlags.b1.sec = 0;
			Task09_PeriodicJobs();
		}
		if (g_stateFlags.b1.min) {
			g_stateFlags.b1.min = 0;
			Task09_MinuteJobs();
		}
		if (g_stateFlags.b1.hour) {
			g_stateFlags.b1.hour = 0;
			SoftClock_HourHook();
		}
		if (g_stateFlags.b2.week) {
			g_stateFlags.b2.week = 0;
			EnergyStats_ResetBlk1();
		}
		if (g_stateFlags.b1.month) {
			g_stateFlags.b1.month = 0;
			EnergyStats_ResetBlk2();
		}
		if (g_stateFlags.b1.year) {
			g_stateFlags.b1.year = 0;
			EnergyStats_NewYear();
		}
	}
}
