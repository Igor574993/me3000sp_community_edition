/* Settings blocks written with Sofar FC 0x51 (registers 0x6000..0x6004). Each returns 0 = ok,
 * 1 = wrong block length byte. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/util.h"
#include "me3k/inv_status.h"
#include "me3k/clock.h"

/* 0x36F20 - block 0x6000: 24 hourly values (big-endian); g_pvEnergyHoursSum = sum of the hours
 * already passed today */
uint8_t Energy_SetHourly(uint8_t *d)
{
	uint8_t i;
	uint8_t hour;
	if (d[0] != MBLEN_ENERGY_HOURS)
		return 1;
	hour = BcdToBin(g_clockBcd.hour);
	g_pvEnergyHoursSum = 0;
	for (i = 0; i < 24; i++) {
		g_energyHourly[i] = (d[1 + i * 2] << 8) | d[2 + i * 2];
		if (i < hour)
			g_pvEnergyHoursSum += g_energyHourly[i];
	}
	Energy_SaveHourly();
	return 0;
}

/* 0x36DD8 - block 0x6003: 32-bit total (big-endian) into g_pvEnergyTotal; g_pvEnergyTotalBase = what
 * is left after the status value at +0x32 */
uint8_t Energy_SetTotal(uint8_t *d)
{
	if (d[0] != MBLEN_ENERGY_TOTAL)
		return 1;
	g_pvEnergyTotal = (d[1] << 24) | (d[2] << 16) | (d[3] << 8) | d[4];
	PvEnergyTotal_Save();
	if (g_invStatus.pvToday < g_pvEnergyTotal)
		g_pvEnergyTotalBase = g_pvEnergyTotal - g_invStatus.pvToday;
	else
		g_pvEnergyTotalBase = 0;
	PvEnergyTotalBase_Save();
	g_pvEnergyTotalPrev = 0;
	return 0;
}

/* 0x36CF4 - block 0x6001: 31 daily values (EEPROM 0xD0 + 2 * day); g_pvEnergyMonthBase = this month
 * up to yesterday, g_pvEnergyYearBase = that plus the months already passed */
uint8_t Energy_SetDaily(uint8_t *d)
{
	uint8_t b[2];
	uint8_t i;
	uint8_t month;
	uint8_t day;
	if (d[0] != MBLEN_ENERGY_DAYS)
		return 1;
	day = BcdToBin(g_clockBcd.day);
	g_pvEnergyMonthBase = 0;
	for (i = 0; i < 31; i++) {
		g_energyDaily[i] = (d[1 + i * 2] << 8) | d[2 + i * 2];
		b[0] = d[2 + i * 2];
		b[1] = d[1 + i * 2];
		Eeprom_Write(b, EE_ENERGY_DAILY + i * 2, 2);
		Eeprom_Write(b, EE_ENERGY_DAILY + i * 2 + EE_MIRROR, 2);
		if (i < day - 1)
			g_pvEnergyMonthBase += g_energyDaily[i];
	}
	g_pvEnergyYearBase = g_pvEnergyMonthBase;
	month = BcdToBin(g_clockBcd.month);
	if (month > 0 && month <= 12) {
		for (i = 0; i < month - 1; i++)
			g_pvEnergyYearBase += g_energyMonthly[i];
	}
	return 0;
}

/* 0x36E44 - block 0x6002: 12 monthly values (EEPROM 0x10E + 4 * month) */
uint8_t Energy_SetMonthly(uint8_t *d)
{
	uint8_t b[4];
	uint8_t i;
	uint8_t month;
	if (d[0] != MBLEN_ENERGY_MONTHS)
		return 1;
	month = BcdToBin(g_clockBcd.month);
	g_pvEnergyYearBase = g_pvEnergyMonthBase;
	for (i = 0; i < 12; i++) {
		g_energyMonthly[i] = (d[1 + i * 4] << 24) | (d[2 + i * 4] << 16) | (d[3 + i * 4] << 8) | d[4 + i * 4];
		b[0] = d[4 + i * 4];
		b[1] = d[3 + i * 4];
		b[2] = d[2 + i * 4];
		b[3] = d[1 + i * 4];
		Eeprom_Write(b, EE_ENERGY_MONTHLY + i * 4, 4);
		Eeprom_Write(b, EE_ENERGY_MONTHLY + i * 4 + EE_MIRROR, 4);
		if (i < month - 1)
			g_pvEnergyYearBase += g_energyMonthly[i];
	}
	return 0;
}

/* 0x36F8C - block 0x6004: one yearly value (d[0] = year 1..20) or all 20 (d[0] = 0xFF) */
uint8_t Energy_SetYearly(uint8_t *d)
{
	uint8_t b[4];
	uint8_t i;
	uint8_t n;
	n = d[0];
	if (n > 0 && n <= 20) {
		if (d[1] != MBLEN_ENERGY_TOTAL)
			return 1;
		g_energyYearly[n - 1] = (d[2] << 24) | (d[3] << 16) | (d[4] << 8) | d[5];
		b[0] = d[5];
		b[1] = d[4];
		b[2] = d[3];
		b[3] = d[2];
		Energy_SaveYear(n, b);
	} else if (n == ENERGY_YEARS_ALL) {
		if (d[1] != MBLEN_ENERGY_YEARS)
			return 1;
		for (i = 0; i < 20; i++) {
			g_energyYearly[i] = (d[2 + i * 4] << 24) | (d[3 + i * 4] << 16) | (d[4 + i * 4] << 8) | d[5 + i * 4];
			b[0] = d[5 + i * 4];
			b[1] = d[4 + i * 4];
			b[2] = d[3 + i * 4];
			b[3] = d[2 + i * 4];
			Energy_SaveYear(i + 1, b);
		}
	} else {
		return 1;
	}
	return 0;
}
