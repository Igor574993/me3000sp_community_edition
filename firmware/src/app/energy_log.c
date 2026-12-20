/* 0x4A5A8 - energy logging, once a second while g_stateFlags +5 bit 0 is set: hourly PV (odd
 * minutes, :58), daily (minute % 5 == 4, :50), monthly (:47) and yearly (:45) records to EEPROM,
 * running sums, the three EEPROM saves of the minute cycle and every 15 minutes the energy delta
 * to the SD card CSV files (daily :10, monthly :20, yearly :40). */
#include <stdint.h>
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/clock.h"
#include "me3k/ce.h"

#define SNAP() \
	g_energyStatsAtStart[0] = g_energyStats[0].w[4]; \
	g_energyStatsAtStart[2] = g_energyStats[0].w[2]; \
	g_energyStatsAtStart[1] = g_energyStats[0].w[3]; \
	g_energyStatsAtStart[3] = g_energyStats[0].w[5]; \
	g_energyStatsAtStart[4] = g_energyStats[0].w[1]; \
	g_energyStatsAtStart[5] = g_energyStats[0].w[0]
#define DELTA(d, s) g_energyDelta.v[d] = g_energyStats[0].w[s] > g_energyStatsAtStart[d] ? g_energyStats[0].w[s] - g_energyStatsAtStart[d] : 0

void EnergyLog_Tick(void)
{
	uint8_t b[4] = {0};
	uint32_t sum;
	int min;
	uint16_t v;
	uint8_t hour;
	int day;
	int mon;

	if (!g_stateFlags.b5.logOn)
		return;
	if (!g_energySnapValid) {
		g_energySnapValid = 1;
		SNAP();
	}
	min = BcdToBin(g_clockBcd.min);
	hour = BcdToBin(g_clockBcd.hour);
	if (min % 2 == 1 && g_clockBcd.sec == 0x58) {
		if (g_invStatus.pvToday > g_pvEnergyHoursSum) {
			v = g_invStatus.pvToday - g_pvEnergyHoursSum;
			if (g_clockBcd.min == 0x59)
				g_pvEnergyHoursSum = g_invStatus.pvToday;
		} else {
			v = 0;
		}
		hour = BcdToBin(g_clockBcd.hour);
		if (hour < 24) {
			g_energyHourly[hour] = v;
			b[0] = v;
			b[1] = (unsigned)v >> 8;
			Eeprom_Write(b, 0xA0 + hour * 2, 2);
			Eeprom_Write(b, 0xA0 + hour * 2 + 0x4000, 2);
		}
	}
	if (g_clockBcd.min == 0x59 && g_clockBcd.sec >= 0x58)
		g_pvEnergyHoursSum = g_invStatus.pvToday;
	if (min % 5 == 4 && g_clockBcd.sec == 0x50) {
		v = g_invStatus.pvToday;
		day = BcdToBin(g_clockBcd.day);
		if (day > 0 && day <= 31) {
			g_energyDaily[day - 1] = v;
			b[0] = v;
			b[1] = (unsigned)v >> 8;
			Eeprom_Write(b, 0xD0 + (day - 1) * 2, 2);
			Eeprom_Write(b, 0xD0 + (day - 1) * 2 + 0x4000, 2);
		}
	}
	if (min % 5 == 4 && g_clockBcd.sec == 0x47) {
		sum = g_invStatus.pvToday + g_pvEnergyMonthBase;
		mon = BcdToBin(g_clockBcd.month);
		if (mon > 0 && mon <= 12) {
			g_energyMonthly[mon - 1] = sum;
			b[0] = sum;
			b[1] = sum >> 8;
			b[2] = sum >> 16;
			b[3] = sum >> 24;
			Eeprom_Write(b, 0x10E + (mon - 1) * 4, 4);
			Eeprom_Write(b, 0x10E + (mon - 1) * 4 + 0x4000, 4);
		}
	}
	if (min % 5 == 4 && g_clockBcd.sec == 0x45) {
		sum = g_invStatus.pvToday + g_pvEnergyYearBase;
		g_energyYearly[0] = sum;
		b[0] = sum;
		b[1] = sum >> 8;
		b[2] = sum >> 16;
		b[3] = sum >> 24;
		YearRec_Save(b);
	}
	sum = g_invStatus.pvToday + g_pvEnergyTotalBase;
	g_pvEnergyTotal = sum;
	if (min % 12 == 11 && g_clockBcd.sec == 0x38)
		PvEnergyTotal_Save();
	sum = g_invStatus.todayB + g_energyTotalBBase;
	g_energyTotalB = sum;
	if (min % 12 == 9 && g_clockBcd.sec == 0x28)
		EnergyTotalB_Save();
	sum = g_invStatus.todayC + g_energyTotalCBase;
	g_energyTotalC = sum;
	if (min % 12 == 7 && g_clockBcd.sec == 0x18)
		EnergyTotalC_Save();
	/* CE_MODIFIED: each CSV line with the scheduler locked, and none while an update or a service
	 * screen has the card or no card is there (CE_Card_Lock, gcc/port/ce_menu.c): that line is left
	 * out; the EEPROM part goes on (original: no such test, no lock) */
	if (min % 15 == 8 && g_clockBcd.sec == 0x10) {
		DELTA(0, 4);
		DELTA(2, 2);
		DELTA(1, 3);
		DELTA(3, 5);
		DELTA(4, 1);
		DELTA(5, 0);
		SNAP();
		if (CE_Card_Lock()) {   /* CE_MODIFIED */
			EnergyCsv_AddDay(g_energyDelta);
			CE_Card_Unlock();
		}
		g_pvEnergyTodaySaved = g_invStatus.pvToday;
		PvEnergyTodaySaved_Save();
	}
	if (min % 15 == 10 && g_clockBcd.sec == 0x20 && CE_Card_Lock()) {   /* CE_MODIFIED */
		EnergyCsv_AddMonth(g_energyDelta);
		CE_Card_Unlock();
	}
	if (min % 15 == 12 && g_clockBcd.sec == 0x40 && CE_Card_Lock()) {   /* CE_MODIFIED */
		EnergyCsv_AddYear(g_energyDelta);
		CE_Card_Unlock();
	}
}
