/* 0x23870 - save all counters (power failing / shutdown): run time and clock, the energy blocks,
 * today's energy into the hour / day / month / year records (EEPROM, both copies) and the totals */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/inv_status.h"
#include "me3k/os.h"

void Energy_SaveAll(void)
{
	uint8_t b[12] = {0};
	uint8_t h;
	uint16_t v;
	uint16_t t;
	uint8_t d;
	uint8_t m;

	RunClock_Save();
	ChargeTime_Save();
	RunTime_Save();
	CountryUnlock_Save();
	OSTimeDly(20);
	EnergyStats_StampAll();
	if (g_invStatus.pvToday > g_pvEnergyHoursSum) {
		v = g_invStatus.pvToday - g_pvEnergyHoursSum;
		h = BcdToBin(g_clockBcd.hour);
		if (h < 24) {
			g_energyHourly[h] = v;
			b[0] = v;
			b[1] = (unsigned)v >> 8;
			Eeprom_Write(b, EE_ENERGY_HOURLY + h * 2, 2);
			Eeprom_Write(b, EE_ENERGY_HOURLY + h * 2 + EE_MIRROR, 2);
		}
	}
	OSTimeDly(20);
	g_pvEnergyTotal = g_invStatus.pvToday + g_pvEnergyTotalBase;
	PvEnergyTotal_Save();
	g_energyTotalB = g_invStatus.todayB + g_energyTotalBBase;
	EnergyTotalB_Save();
	g_energyTotalC = g_invStatus.todayC + g_energyTotalCBase;
	EnergyTotalC_Save();
	v = g_invStatus.pvToday;
	d = BcdToBin(g_clockBcd.day);
	if (d > 0 && d <= 31) {
		g_energyDaily[d - 1] = v;
		b[0] = v;
		b[1] = (unsigned)v >> 8;
		Eeprom_Write(b, EE_ENERGY_DAILY + (d - 1) * 2, 2);
		Eeprom_Write(b, EE_ENERGY_DAILY + (d - 1) * 2 + EE_MIRROR, 2);
	}
	t = g_invStatus.pvToday + *(const uint16_t *)&g_pvEnergyMonthBase;   /* its low half, as built */
	m = BcdToBin(g_clockBcd.month);
	if (m > 0 && m <= 12) {
		g_energyMonthly[m - 1] = t;
		b[0] = t;
		b[1] = (unsigned)t >> 8;
		b[2] = 0;
		b[3] = 0;
		Eeprom_Write(b, EE_ENERGY_MONTHLY + (m - 1) * 4, 4);
		Eeprom_Write(b, EE_ENERGY_MONTHLY + (m - 1) * 4 + EE_MIRROR, 4);
	}
	t = g_invStatus.pvToday + *(const uint16_t *)&g_pvEnergyYearBase;   /* its low half, as built */
	g_energyYearly[0] = t;
	b[0] = t;
	b[1] = (unsigned)t >> 8;
	b[2] = 0;
	b[3] = 0;
	YearRec_Save(b);
}
