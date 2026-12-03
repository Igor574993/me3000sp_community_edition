/* 0x4B4CC - software clock tick: b0.f0..f2 form a divide-by-8 counter (one second), then the BCD
 * clock (g_clockBcd) counts seconds, minutes, hours and the weekday; b1 bits flag what
 * rolled over (for the tasks), the day roll-over also restarts the daily energy counters. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct OS_EVENT OS_EVENT;
extern struct {
	struct { u8 div0 : 1; u8 div1 : 1; u8 div2 : 1; u8 f3 : 5; } b0;
	struct { u8 tick : 1; u8 half : 1; u8 sec : 1; u8 min : 1; u8 hour : 1; u8 day : 1; u8 month : 1; u8 year : 1; } b1;
	struct { u8 f0 : 4; u8 week : 1; u8 f5 : 3; } b2;
} g_stateFlags;   /* 0x100014B0 */
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern struct { u8 b[0x32]; u16 x32; } g_invStatus;   /* 0x100014D6 */
extern OS_EVENT *g_semTask09;
extern u32 likely_g_pvEnergyTotal, g_energyTotalB, g_energyTotalC, likely_g_pvEnergyTotalBase, g_energyTotalBBase, g_energyTotalCBase;   /* 0x2007C114 0x2007C11C 0x2007C124 0x2007C138 0x2007C13C 0x2007C140 */
extern void Bcd_IncN(u8 *bcd, u8 n);
extern u8 OSSemPost(OS_EVENT *pevent);
extern void likely_PvEnergyTotalBase_Save(void), EnergyTotalBBase_Save(void), EnergyTotalCBase_Save(void);   /* 0x5000C 0x4FEEC 0x4FF7C */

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
				Bcd_IncN(&g_clockBcd[0], 1);
				OSSemPost(g_semTask09);
				if (g_clockBcd[0] >= 0x60) {
					g_stateFlags.b1.min = 1;
					g_clockBcd[0] = 0;
					Bcd_IncN(&g_clockBcd[1], 1);
					if (g_clockBcd[1] >= 0x60) {
						g_stateFlags.b1.hour = 1;
						g_clockBcd[1] = 0;
						Bcd_IncN(&g_clockBcd[2], 1);
						if (g_clockBcd[2] >= 0x24) {
							g_stateFlags.b1.day = 1;
							g_clockBcd[2] = 0;
							Bcd_IncN(&g_clockBcd[3], 1);
							g_invStatus.x32 = 0;
							likely_g_pvEnergyTotalBase = likely_g_pvEnergyTotal;
							likely_PvEnergyTotalBase_Save();
							g_energyTotalBBase = g_energyTotalB;
							EnergyTotalBBase_Save();
							g_energyTotalCBase = g_energyTotalC;
							EnergyTotalCBase_Save();
							if (g_clockBcd[3] >= 8) {
								g_clockBcd[3] = 1;
								g_stateFlags.b2.week = 1;
							}
						}
					}
				}
			}
		}
	}
}

extern OS_EVENT *OSSemCreate(u16 cnt);
extern void OSSemPend(OS_EVENT *pevent, u32 timeout, u8 *err);
extern u16 g_taskAlive[];
extern void Energy_Update(void), Task09_PeriodicJobs(void), Task09_MinuteJobs(void), Nop_3997c(void);   /* 0x3997C */
extern void EnergyStats_ResetBlk1(void), EnergyStats_ResetBlk2(void), maybe_EnergyStats_NewYear(void);
extern u8 Bcd_DaysInMonth(u8 year, u8 month);   /* days in the month (BCD) */

/* 0x38C04 - Task09: woken every second by the soft clock; runs the per-second jobs and the
 * minute / hour / day / week / month / year roll-overs (date counting, energy statistics) */
void Task09_Calendar(void *pdata)
{
	u8 err;
	u32 timeout;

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
			Bcd_IncN(&g_clockBcd[4], 1);
			if (Bcd_DaysInMonth(g_clockBcd[6], g_clockBcd[5]) < g_clockBcd[4]) {
				g_stateFlags.b1.month = 1;
				g_clockBcd[4] = 1;
				Bcd_IncN(&g_clockBcd[5], 1);
				if (g_clockBcd[5] >= 0x13) {
					g_stateFlags.b1.year = 1;
					g_clockBcd[5] = 1;
					Bcd_IncN(&g_clockBcd[6], 1);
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
			Nop_3997c();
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
			maybe_EnergyStats_NewYear();
		}
	}
}
