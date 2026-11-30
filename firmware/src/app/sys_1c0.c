/* Application functions 0x1C01C..0x1C41F: range checks of big-endian u16 tables, byte sum, BCD
 * date/time check, energy statistics reset and counter resets. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern void MemCopy16(uint8_t *dst, uint8_t *src, uint16_t len);
extern u8 Bcd_AnyInvalid(const u8 *p, u16 n);
extern int Bcd_DaysInMonth(u8 year, u8 mon);
extern int SumWords(uint8_t *p, uint32_t n);

/* 0x1C01C */
u8 SafetyStart_Check(const u8 *p)
{
	u16 a, b, c, d;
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
u8 SafetyFreq_Check(const u8 *p)
{
	u16 a, b, c, d;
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
u8 SafetyVolt_Check(const u8 *p)
{
	u16 a, b, c, d, e;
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
u16 ByteSum(const u8 *p, u16 n)
{
	u16 s = 0;
	u16 i;
	for (i = 0; i < n; i++)
		s += p[i];
	return s;
}

/* 0x1C1F0 - 1 when a BCD {sec, min, hour, wday, mday, mon, year} is invalid */
u8 BcdTime_Invalid(const u8 *t)
{
	if (Bcd_AnyInvalid(t, 7) == 0 && t[5] != 0 && t[5] < 0x13 && t[4] != 0
		&& Bcd_DaysInMonth(t[6], t[5]) >= t[4] && t[3] < 8 && t[2] < 0x24
		&& t[1] < 0x60 && t[0] < 0x60)
		return 0;
	return 1;
}

typedef struct {
	u16 state;
} Status14d6_t;
extern Status14d6_t g_invStatus;   /* 0x100014D6 */

/* 0x1C23C */
u8 Inv_NotRunning(void)
{
	if (g_invStatus.state == INVSTATE_CHARGE || g_invStatus.state == INVSTATE_DISCHARGE)
		return 0;
	return 1;
}

extern u8 likely_g_lastDateStamp[7];   /* 0x2007C0B4 */
extern u8 k_defaultLastDate[7];   /* 0x62217 */
extern void Ee57_Save(void);

/* 0x1C258 - default for EEPROM 0x57 */
void Ee57_Default(void)
{
	MemCopy16(likely_g_lastDateStamp, k_defaultLastDate, 7);
	Ee57_Save();
}

extern u32 g_energyTotalB, g_energyTotalBBase, g_energyTotalC, g_energyTotalCBase;   /* 0x2007C11C 0x2007C13C 0x2007C124 0x2007C140 */
extern u32 likely_g_pvEnergyTotalPrev, g_energyTotalBPrev, g_energyTotalCPrev;   /* 0x2007C118 0x2007C120 0x2007C128 */
extern void Ee19B_Save(void), EnergyTotalBBase_Save(void), EnergyTotalC_Save(void), EnergyTotalCBase_Save(void);   /* 0x4FEEC 0x4FF34 0x4FF7C */

void EnergyTotalB_Clear(void)
{
	g_energyTotalB = 0;
	Ee19B_Save();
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

typedef struct {
	u32 f[8];
	u32 date;
	u32 crc;
} EnergyRec_t;
extern EnergyRec_t g_energyStats[5];
extern u8 g_clockBcd[];   /* 0x2007C0A6 */

/* 0x1C2C4 - clear all energy statistics and save them */
void EnergyStats_ClearAll(void)
{
	u8 i;
	for (i = 0; i < 5; i++)
	{
		g_energyStats[i].f[0] = 0;
		g_energyStats[i].f[1] = 0;
		g_energyStats[i].f[2] = 0;
		g_energyStats[i].f[3] = 0;
		g_energyStats[i].f[4] = 0;
		g_energyStats[i].f[5] = 0;
		g_energyStats[i].f[6] = 0;
		g_energyStats[i].f[7] = 0;
		g_energyStats[i].date = (g_clockBcd[6] << 24) | (g_clockBcd[5] << 16)
			| (g_clockBcd[3] << 8) | g_clockBcd[4];
		g_energyStats[i].crc = SumWords((u8 *)&g_energyStats[i], 9);
		Eeprom_Write(&g_energyStats[i], 0x2200 + i * 40, 40);
		Eeprom_Write(&g_energyStats[i], 0x2200 + i * 40 + 0x4000, 40);
	}
}

typedef struct { u32 a, b, c, d, e, f; } Six_t;
extern Six_t g_energyStatsAtStart;   /* 0x10000FB4 */
extern void Energy_ClearToday(void), Energy_ClearMonth(void), Energy_ClearYear(void), Energy_ClearYears(void);   /* 0x1C5BC 0x1C444 0x1C52C 0x1C610 */
extern void likely_PvEnergyTotal_Clear(void), likely_PvEnergyTotalBase_Clear(void), maybe_PvEnergyTodaySaved_Clear(void);   /* 0x1C48C 0x1C4A0 0x1C4B4 */

/* 0x1C3AC */
void Energy_ClearAll(void)
{
	Energy_ClearToday();
	Energy_ClearMonth();
	Energy_ClearYear();
	Energy_ClearYears();
	likely_PvEnergyTotal_Clear();
	likely_PvEnergyTotalBase_Clear();
	maybe_PvEnergyTodaySaved_Clear();
	EnergyTotalB_Clear();
	EnergyTotalBBase_Clear();
	EnergyTotalC_Clear();
	EnergyTotalCBase_Clear();
	likely_g_pvEnergyTotalPrev = 0;
	g_energyTotalBPrev = 0;
	g_energyTotalCPrev = 0;
	g_energyStatsAtStart.a = 0;
	g_energyStatsAtStart.b = 0;
	g_energyStatsAtStart.c = 0;
	g_energyStatsAtStart.d = 0;
	g_energyStatsAtStart.e = 0;
	g_energyStatsAtStart.f = 0;
}

typedef struct { u8 a, b; u16 pad; u32 c; } Rec0d0_t;
extern Rec0d0_t g_runTime6D;   /* 0x2007C0D0 */
extern void RunTime_Save(void);

/* 0x1C408 */
void RunTime_Clear(void)
{
	g_runTime6D.a = 0;
	g_runTime6D.b = 0;
	g_runTime6D.c = 0;
	RunTime_Save();
}

/* 0x3A5F0: clone of Ee57_Default (tools/clonegen.py) */
extern u8 k_defaultUserPassword[7];   /* 0x62213 */
extern u8 g_userPassword[7];
extern void UserPassword_Save(void);   /* 0x4FA44 */
void UserPassword_Default(void)
{
	MemCopy16(g_userPassword, k_defaultUserPassword, 0x4);
	UserPassword_Save();
}

/* 0x3A4EC - run time: seconds / minutes / counter */
void RunTime_Tick(void)
{
	g_runTime6D.a++;
	if (g_runTime6D.a == 60)
	{
		g_runTime6D.a = 0;
		g_runTime6D.b++;
		if (g_runTime6D.b == 60)
		{
			g_runTime6D.b = 0;
			g_runTime6D.c++;
		}
	}
}

/* 0x3A524 - save the run time counter (EEPROM 0x6D) */
void RunTime_Save(void)
{
	u8 b[4];
	b[0] = g_runTime6D.b;
	b[1] = g_runTime6D.c;
	b[2] = g_runTime6D.c >> 8;
	b[3] = g_runTime6D.c >> 16;
	Eeprom_Write(b, 0x6D, 4);
	Eeprom_Write(b, 0x6D + 0x4000, 4);
}
/* 0x3AD20: clone of RunTime_Tick (tools/clonegen.py) */
extern Rec0d0_t g_runTime69;   /* 0x2007C0C8 */
void RunTime69_Tick(void)
{
	g_runTime69.a++;
	if (g_runTime69.a == 60)
	{
		g_runTime69.a = 0;
		g_runTime69.b++;
		if (g_runTime69.b == 60)
		{
			g_runTime69.b = 0;
			g_runTime69.c++;
		}
	}
}

/* 0x3AD58: clone of RunTime_Save (tools/clonegen.py) */
void RunTime69_Save(void)
{
	u8 b[4];
	b[0] = g_runTime69.b;
	b[1] = g_runTime69.c;
	b[2] = g_runTime69.c >> 8;
	b[3] = g_runTime69.c >> 16;
	Eeprom_Write(b, 0x69, 4);
	Eeprom_Write(b, 0x69 + 0x4000, 4);
}
