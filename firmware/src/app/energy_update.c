/* 0x395E0 - energy bookkeeping at midnight: month/year sums of the daily PV, then the day /
 * month / year / total blocks of g_energyStats (10 words each: 8 counters, BCD date stamp,
 * checksum) add the running counters s[0..7] and are saved to EEPROM 0x2228.. (mirror 0x6228..) */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/util.h"
#include "me3k/sys_flags.h"
#include "me3k/state_flags.h"   /* CE_MODIFIED: linkStarted */

#define STAMP (g_clockBcd.year << 24 | g_clockBcd.month << 16 | g_clockBcd.wday << 8 | d)

/* NO BIN MATCH, SAME EFFECT (Energy_Update): same size; the s[k] += s[i] runs use add r1,r0 in the original and add r0,r1 here (result register) */
void Energy_Update(void)
{
	uint8_t d;

	EnergyDate_SetToday();
	/* CE_MODIFIED: not before the first exchange after a start (linkStarted): the stamp may still hold the
	 * month / year it has to catch up (ilink_exchange.c), and DSPs that answered something (dspAlive)
	 * but no exchange yet would cancel it at midnight; Task09 stamps at the end of its pass (soft_clock.c) */
	if (g_sysFlags.b0.dspAlive && g_stateFlags.b5.linkStarted)
		LastDateStamp_SetNow();
	Energy_ClearToday();
	d = BcdToBin(g_clockBcd.day);
	/* CE_MODIFIED: Task09 calls this before the day moves on, so d is the day that ended (day d is
	 * g_energyDaily[d - 1], last written at 23:59:50). Sofar's added [d - 2], the day before: the month
	 * and year PV lagged a day (or held one day twice after a restart), the last day of a month never
	 * reached the year, until a restart counted them again. */
	if (d >= 1 && d <= 31) {
		g_pvEnergyMonthBase += g_energyDaily[d - 1];
		g_pvEnergyYearBase += g_energyDaily[d - 1];
	}
	d = g_clockBcd.day;
	Bcd_IncN(&d, 1);
	g_energyStatsDate = STAMP;
	g_energyStats[1].w[0] += g_energyStats[0].w[0];
	g_energyStats[1].w[1] += g_energyStats[0].w[1];
	g_energyStats[1].w[2] += g_energyStats[0].w[2];
	g_energyStats[1].w[3] += g_energyStats[0].w[3];
	g_energyStats[1].w[4] += g_energyStats[0].w[4];
	g_energyStats[1].w[5] += g_energyStats[0].w[5];
	g_energyStats[1].w[6] += g_energyStats[0].w[6];
	g_energyStats[1].w[7] += g_energyStats[0].w[7];
	g_energyStats[1].w[8] = STAMP;
	g_energyStats[1].w[9] = SumWords(&g_energyStats[1].w[0], 9);
	Eeprom_Write(&g_energyStats[1].w[0], 0x2228, 40);
	Eeprom_Write(&g_energyStats[1].w[0], 0x6228, 40);
	g_energyStats[2].w[0] += g_energyStats[0].w[0];
	g_energyStats[2].w[1] += g_energyStats[0].w[1];
	g_energyStats[2].w[2] += g_energyStats[0].w[2];
	g_energyStats[2].w[3] += g_energyStats[0].w[3];
	g_energyStats[2].w[4] += g_energyStats[0].w[4];
	g_energyStats[2].w[5] += g_energyStats[0].w[5];
	g_energyStats[2].w[6] += g_energyStats[0].w[6];
	g_energyStats[2].w[7] += g_energyStats[0].w[7];
	g_energyStats[2].w[8] = STAMP;
	g_energyStats[2].w[9] = SumWords(&g_energyStats[2].w[0], 9);
	Eeprom_Write(&g_energyStats[2].w[0], 0x2250, 40);
	Eeprom_Write(&g_energyStats[2].w[0], 0x6250, 40);
	g_energyStats[3].w[0] += g_energyStats[0].w[0];
	g_energyStats[3].w[1] += g_energyStats[0].w[1];
	g_energyStats[3].w[2] += g_energyStats[0].w[2];
	g_energyStats[3].w[3] += g_energyStats[0].w[3];
	g_energyStats[3].w[4] += g_energyStats[0].w[4];
	g_energyStats[3].w[5] += g_energyStats[0].w[5];
	g_energyStats[3].w[6] += g_energyStats[0].w[6];
	g_energyStats[3].w[7] += g_energyStats[0].w[7];
	g_energyStats[3].w[8] = STAMP;
	g_energyStats[3].w[9] = SumWords(&g_energyStats[3].w[0], 9);
	Eeprom_Write(&g_energyStats[3].w[0], 0x2278, 40);
	Eeprom_Write(&g_energyStats[3].w[0], 0x6278, 40);
	g_energyStats[4].w[0] += g_energyStats[0].w[0];
	g_energyStats[4].w[1] += g_energyStats[0].w[1];
	g_energyStats[4].w[2] += g_energyStats[0].w[2];
	g_energyStats[4].w[3] += g_energyStats[0].w[3];
	g_energyStats[4].w[4] += g_energyStats[0].w[4];
	g_energyStats[4].w[5] += g_energyStats[0].w[5];
	g_energyStats[4].w[6] += g_energyStats[0].w[6];
	g_energyStats[4].w[7] += g_energyStats[0].w[7];
	g_energyStats[4].w[8] = STAMP;
	g_energyStats[4].w[9] = SumWords(&g_energyStats[4].w[0], 9);
	Eeprom_Write(&g_energyStats[4].w[0], 0x22A0, 40);
	Eeprom_Write(&g_energyStats[4].w[0], 0x62A0, 40);
}

