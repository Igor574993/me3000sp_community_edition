/* Settings blocks written with Sofar FC 0x51 (registers 0x6000..0x6004). Each returns 0 = ok,
 * 1 = wrong block length byte. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern u8 BcdToBin(u8 b);
extern u8 g_clockBcd[7];              /* 0x2007C0A6 BCD clock */
extern u16 likely_g_pvEnergyHoursSum;   /* 0x2007C12C */
extern u16 likely_g_energyHourly[24];
extern u32 likely_g_pvEnergyTotal, likely_g_pvEnergyTotalPrev, likely_g_pvEnergyTotalBase;   /* 0x2007C114 0x2007C118 0x2007C138 */
extern struct { u8 b[0x32]; u16 x32; } g_invStatus;   /* 0x100014D6 */
extern void likely_Energy_SaveHourly(void), likely_PvEnergyTotal_Save(void), likely_PvEnergyTotalBase_Save(void);   /* 0x4FFC4 0x5000C */

/* 0x36F20 - block 0x6000: 24 hourly values (big-endian); likely_g_pvEnergyHoursSum = sum of the hours
 * already passed today */
u8 likely_Energy_SetHourly(u8 *d)
{
	u8 i;
	u8 hour;
	if (d[0] != 0x30)
		return 1;
	hour = BcdToBin(g_clockBcd[2]);
	likely_g_pvEnergyHoursSum = 0;
	for (i = 0; i < 24; i++) {
		likely_g_energyHourly[i] = (d[1 + i * 2] << 8) | d[2 + i * 2];
		if (i < hour)
			likely_g_pvEnergyHoursSum += likely_g_energyHourly[i];
	}
	likely_Energy_SaveHourly();
	return 0;
}

/* 0x36DD8 - block 0x6003: 32-bit total (big-endian) into likely_g_pvEnergyTotal; likely_g_pvEnergyTotalBase = what
 * is left after the status value at +0x32 */
u8 likely_Energy_SetTotal(u8 *d)
{
	if (d[0] != 4)
		return 1;
	likely_g_pvEnergyTotal = (d[1] << 24) | (d[2] << 16) | (d[3] << 8) | d[4];
	likely_PvEnergyTotal_Save();
	if (g_invStatus.x32 < likely_g_pvEnergyTotal)
		likely_g_pvEnergyTotalBase = likely_g_pvEnergyTotal - g_invStatus.x32;
	else
		likely_g_pvEnergyTotalBase = 0;
	likely_PvEnergyTotalBase_Save();
	likely_g_pvEnergyTotalPrev = 0;
	return 0;
}

extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern u16 likely_g_energyDaily[31];            /* daily energy of this month */
extern u32 likely_g_energyMonthly[12];            /* monthly energy of this year */
extern u32 likely_g_energyYearly[20];            /* yearly energy */
extern u32 likely_g_pvEnergyMonthBase, likely_g_pvEnergyYearBase;   /* 0x2007C130 0x2007C134 */
extern void likely_Energy_SaveYear(u8 year, u8 *le32);

/* 0x36CF4 - block 0x6001: 31 daily values (EEPROM 0xD0 + 2 * day); likely_g_pvEnergyMonthBase = this month
 * up to yesterday, likely_g_pvEnergyYearBase = that plus the months already passed */
u8 likely_Energy_SetDaily(u8 *d)
{
	u8 b[2];
	u8 i;
	u8 month;
	u8 day;
	if (d[0] != 0x3E)
		return 1;
	day = BcdToBin(g_clockBcd[4]);
	likely_g_pvEnergyMonthBase = 0;
	for (i = 0; i < 31; i++) {
		likely_g_energyDaily[i] = (d[1 + i * 2] << 8) | d[2 + i * 2];
		b[0] = d[2 + i * 2];
		b[1] = d[1 + i * 2];
		Eeprom_Write(b, 0xD0 + i * 2, 2);
		Eeprom_Write(b, 0xD0 + i * 2 + 0x4000, 2);
		if (i < day - 1)
			likely_g_pvEnergyMonthBase += likely_g_energyDaily[i];
	}
	likely_g_pvEnergyYearBase = likely_g_pvEnergyMonthBase;
	month = BcdToBin(g_clockBcd[5]);
	if (month > 0 && month <= 12) {
		for (i = 0; i < month - 1; i++)
			likely_g_pvEnergyYearBase += likely_g_energyMonthly[i];
	}
	return 0;
}

/* 0x36E44 - block 0x6002: 12 monthly values (EEPROM 0x10E + 4 * month) */
u8 likely_Energy_SetMonthly(u8 *d)
{
	u8 b[4];
	u8 i;
	u8 month;
	if (d[0] != 0x30)
		return 1;
	month = BcdToBin(g_clockBcd[5]);
	likely_g_pvEnergyYearBase = likely_g_pvEnergyMonthBase;
	for (i = 0; i < 12; i++) {
		likely_g_energyMonthly[i] = (d[1 + i * 4] << 24) | (d[2 + i * 4] << 16) | (d[3 + i * 4] << 8) | d[4 + i * 4];
		b[0] = d[4 + i * 4];
		b[1] = d[3 + i * 4];
		b[2] = d[2 + i * 4];
		b[3] = d[1 + i * 4];
		Eeprom_Write(b, 0x10E + i * 4, 4);
		Eeprom_Write(b, 0x10E + i * 4 + 0x4000, 4);
		if (i < month - 1)
			likely_g_pvEnergyYearBase += likely_g_energyMonthly[i];
	}
	return 0;
}

/* 0x36F8C - block 0x6004: one yearly value (d[0] = year 1..20) or all 20 (d[0] = 0xFF) */
u8 likely_Energy_SetYearly(u8 *d)
{
	u8 b[4];
	u8 i;
	u8 n;
	n = d[0];
	if (n > 0 && n <= 20) {
		if (d[1] != 4)
			return 1;
		likely_g_energyYearly[n - 1] = (d[2] << 24) | (d[3] << 16) | (d[4] << 8) | d[5];
		b[0] = d[5];
		b[1] = d[4];
		b[2] = d[3];
		b[3] = d[2];
		likely_Energy_SaveYear(n, b);
	} else if (n == 0xFF) {
		if (d[1] != 0x50)
			return 1;
		for (i = 0; i < 20; i++) {
			likely_g_energyYearly[i] = (d[2 + i * 4] << 24) | (d[3 + i * 4] << 16) | (d[4 + i * 4] << 8) | d[5 + i * 4];
			b[0] = d[5 + i * 4];
			b[1] = d[4 + i * 4];
			b[2] = d[3 + i * 4];
			b[3] = d[2 + i * 4];
			likely_Energy_SaveYear(i + 1, b);
		}
	} else {
		return 1;
	}
	return 0;
}
