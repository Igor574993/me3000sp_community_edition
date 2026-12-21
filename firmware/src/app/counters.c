/* Application functions 0x1C01C..0x1C41F: range checks of big-endian uint16_t tables, byte sum, BCD
 * date/time check, energy statistics reset and counter resets. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/clock.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/as_built.h"
#include "me3k/events.h"
#include "me3k/inv_status.h"
ME3K_AS_BUILT(int, Bcd_DaysInMonth_int, Bcd_DaysInMonth, (uint8_t year, uint8_t mon));   /* defined returning uint8_t; see me3k/as_built.h */

/* 0x1C01C */
uint8_t SafetyStart_Check(const uint8_t *p)
{
	uint16_t a, b, c, d;
	a = p[8]; a <<= 8; a |= p[9];
	b = p[10]; b <<= 8; b |= p[11];
	c = p[12]; c <<= 8; c |= p[13];
	d = p[14]; d <<= 8; d |= p[15];
	if (a > 2900 || a < 1000)
		return 1;
	if (b > 2900 || b < 1000)
		return 1;
	if (c > 6500 || c < 4000)
		return 1;
	if (d > 6500 || d < 4000)
		return 1;
	return 0;
}

/* 0x1C0A4 */
uint8_t SafetyFreq_Check(const uint8_t *p)
{
	uint16_t a, b, c, d;
	a = p[2]; a <<= 8; a |= p[3];
	b = p[6]; b <<= 8; b |= p[7];
	c = p[10]; c <<= 8; c |= p[11];
	d = p[14]; d <<= 8; d |= p[15];
	if (a > 6500 || a < 4000)
		return 1;
	if (b > 6500 || b < 4000)
		return 1;
	if (c > 6500 || c < 4000)
		return 1;
	if (d > 6500 || d < 4000)
		return 1;
	return 0;
}

/* 0x1C12C */
uint8_t SafetyVolt_Check(const uint8_t *p)
{
	uint16_t a, b, c, d, e;
	a = p[2]; a <<= 8; a |= p[3];
	b = p[6]; b <<= 8; b |= p[7];
	c = p[10]; c <<= 8; c |= p[11];
	d = p[14]; d <<= 8; d |= p[15];
	e = p[18]; e <<= 8; e |= p[19];
	if (a > 2900 || a < 1000)
		return 1;
	if (b > 2900 || b < 1000)
		return 1;
	if (c > 2900 || c < 1000)
		return 1;
	if (d > 2900 || d < 900)
		return 1;
	if (e > 2900 || e < 1000)
		return 1;
	return 0;
}

/* 0x1C1D4 - byte sum */
uint16_t ByteSum(const uint8_t *p, uint16_t n)
{
	uint16_t s = 0;
	uint16_t i;
	for (i = 0; i < n; i++)
		s += p[i];
	return s;
}

/* 0x1C1F0 - 1 when a BCD {sec, min, hour, wday, mday, mon, year} is invalid */
uint8_t BcdTime_Invalid(const void *time)
{
	const uint8_t *t = time;

	if (Bcd_AnyInvalid(t, 7) == 0 && t[5] != 0 && t[5] < 0x13 && t[4] != 0
		&& Bcd_DaysInMonth_int(t[6], t[5]) >= t[4] && t[3] < 8 && t[2] < 0x24
		&& t[1] < 0x60 && t[0] < 0x60)
		return 0;
	return 1;
}

/* 0x1C23C */
uint8_t Inv_NotRunning(void)
{
	if (g_invStatus.state == INVSTATE_CHARGE || g_invStatus.state == INVSTATE_DISCHARGE)
		return 0;
	return 1;
}

/* 0x1C258 - default for EEPROM 0x57 */
void LastDateStamp_Default(void)
{
	MemCopy16(g_lastDateStamp, k_defaultLastDate, 7);
	LastDateStamp_Save();
}

void EnergyTotalB_Clear(void)
{
	g_energyTotalB = 0;
	EnergyTotalB_Save();
}

void EnergyTotalBBase_Clear(void)
{
	g_energyTotalBBase = 0;
	EnergyTotalBBase_Save();
}

void EnergyTotalC_Clear(void)
{
	g_energyTotalC = 0;
	EnergyTotalC_Save();
}

void EnergyTotalCBase_Clear(void)
{
	g_energyTotalCBase = 0;
	EnergyTotalCBase_Save();
}

/* 0x1C2C4 - clear all energy statistics and save them */
void EnergyStats_ClearAll(void)
{
	uint8_t i;
	for (i = 0; i < 5; i++)
	{
		g_energyStats[i].v[0] = 0;
		g_energyStats[i].v[1] = 0;
		g_energyStats[i].v[2] = 0;
		g_energyStats[i].v[3] = 0;
		g_energyStats[i].v[4] = 0;
		g_energyStats[i].v[5] = 0;
		g_energyStats[i].v[6] = 0;
		g_energyStats[i].v[7] = 0;
		g_energyStats[i].date = (g_clockBcd.year << 24) | (g_clockBcd.month << 16)
			| (g_clockBcd.wday << 8) | g_clockBcd.day;
		g_energyStats[i].sum = SumWords((uint8_t *)&g_energyStats[i], 9);
		Eeprom_Write(&g_energyStats[i], EE_ENERGY_REC(i), EE_ENERGY_REC_SIZE);
		Eeprom_Write(&g_energyStats[i], EE_ENERGY_REC(i) + EE_MIRROR, EE_ENERGY_REC_SIZE);
	}
}

/* 0x1C3AC */
void Energy_ClearAll(void)
{
	Energy_ClearToday();
	Energy_ClearMonth();
	Energy_ClearYear();
	Energy_ClearYears();
	PvEnergyTotal_Clear();
	PvEnergyTotalBase_Clear();
	PvEnergyTodaySaved_Clear();
	EnergyTotalB_Clear();
	EnergyTotalBBase_Clear();
	EnergyTotalC_Clear();
	EnergyTotalCBase_Clear();
	g_pvEnergyTotalPrev = 0;
	g_energyTotalBPrev = 0;
	g_energyTotalCPrev = 0;
	g_energyStatsAtStart[0] = 0;
	g_energyStatsAtStart[1] = 0;
	g_energyStatsAtStart[2] = 0;
	g_energyStatsAtStart[3] = 0;
	g_energyStatsAtStart[4] = 0;
	g_energyStatsAtStart[5] = 0;
}

/* 0x1C408 */
void RunTime_Clear(void)
{
	g_runTime.sec = 0;
	g_runTime.min = 0;
	g_runTime.hours = 0;
	RunTime_Save();
}

/* 0x3A5F0: clone of LastDateStamp_Default (tools/clonegen.py) */
void UserPassword_Default(void)
{
	MemCopy16(g_userPassword, k_defaultUserPassword, 0x4);
	UserPassword_Save();
}

/* 0x3A4EC - run time: seconds / minutes / counter */
void RunTime_Tick(void)
{
	g_runTime.sec++;
	if (g_runTime.sec == 60)
	{
		g_runTime.sec = 0;
		g_runTime.min++;
		if (g_runTime.min == 60)
		{
			g_runTime.min = 0;
			g_runTime.hours++;
		}
	}
}

/* 0x3A524 - save the run time counter (EEPROM 0x6D) */
void RunTime_Save(void)
{
	uint8_t b[4];
	b[0] = g_runTime.min;
	b[1] = g_runTime.hours;
	b[2] = g_runTime.hours >> 8;
	b[3] = g_runTime.hours >> 16;
	Eeprom_Write(b, EE_RUN_TIME, 4);
	Eeprom_Write(b, EE_RUN_TIME + EE_MIRROR, 4);
}
/* 0x3AD20: clone of RunTime_Tick (tools/clonegen.py) */
void ChargeTime_Tick(void)
{
	g_chargeTime.sec++;
	if (g_chargeTime.sec == 60)
	{
		g_chargeTime.sec = 0;
		g_chargeTime.min++;
		if (g_chargeTime.min == 60)
		{
			g_chargeTime.min = 0;
			g_chargeTime.hours++;
		}
	}
}

/* 0x3AD58: clone of RunTime_Save (tools/clonegen.py) */
void ChargeTime_Save(void)
{
	uint8_t b[4];
	b[0] = g_chargeTime.min;
	b[1] = g_chargeTime.hours;
	b[2] = g_chargeTime.hours >> 8;
	b[3] = g_chargeTime.hours >> 16;
	Eeprom_Write(b, EE_CHARGE_TIME, 4);
	Eeprom_Write(b, EE_CHARGE_TIME + EE_MIRROR, 4);
}
