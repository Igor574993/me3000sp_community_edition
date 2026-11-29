/* 0x23870 - save all counters (power failing / shutdown): run time and clock, the energy blocks,
 * today's energy into the hour / day / month / year records (EEPROM, both copies) and the totals */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern struct { u8 b[0x32]; u16 today; u8 b34[0x1E]; u16 x52; u16 x54; } g_invStatus;   /* 0x100014D6 */
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern u16 likely_g_pvEnergyHoursSum, likely_g_pvEnergyMonthBase, likely_g_pvEnergyYearBase;   /* 0x2007C12C 0x2007C130 0x2007C134 */
extern u32 likely_g_pvEnergyTotal, g_energyTotalB, g_energyTotalC, likely_g_pvEnergyTotalBase, g_energyTotalBBase, g_energyTotalCBase;   /* 0x2007C114 0x2007C11C 0x2007C124 0x2007C138 0x2007C13C 0x2007C140 */
extern u16 likely_g_energyHourly[24];
extern u16 likely_g_energyDaily[31];
extern u32 likely_g_energyMonthly[12];
extern u32 likely_g_energyYearly[20];
extern void RunClock_Save(void), RunTime69_Save(void), RunTime_Save(void), CountryUnlock_Save(void);   /* 0x4DDCC 0x3AD58 */
extern void OSTimeDly(u16 ticks);
extern void EnergyStats_StampAll(void), likely_PvEnergyTotal_Save(void), Ee19B_Save(void), EnergyTotalC_Save(void);   /* 0x4FFC4 0x4FF34 */
extern void EeRec13F_Save(u8 *b);
extern u8 BcdToBin(u8 b);
extern void Eeprom_Write(const void *src, u16 addr, u16 len);

void likely_Energy_SaveAll(void)
{
	u8 b[12] = {0};
	u8 h;
	u16 v;
	u16 t;
	u8 d;
	u8 m;

	RunClock_Save();
	RunTime69_Save();
	RunTime_Save();
	CountryUnlock_Save();
	OSTimeDly(20);
	EnergyStats_StampAll();
	if (g_invStatus.today > likely_g_pvEnergyHoursSum) {
		v = g_invStatus.today - likely_g_pvEnergyHoursSum;
		h = BcdToBin(g_clockBcd[2]);
		if (h < 24) {
			likely_g_energyHourly[h] = v;
			b[0] = v;
			b[1] = (unsigned)v >> 8;
			Eeprom_Write(b, 0xA0 + h * 2, 2);
			Eeprom_Write(b, 0xA0 + h * 2 + 0x4000, 2);
		}
	}
	OSTimeDly(20);
	likely_g_pvEnergyTotal = g_invStatus.today + likely_g_pvEnergyTotalBase;
	likely_PvEnergyTotal_Save();
	g_energyTotalB = g_invStatus.x52 + g_energyTotalBBase;
	Ee19B_Save();
	g_energyTotalC = g_invStatus.x54 + g_energyTotalCBase;
	EnergyTotalC_Save();
	v = g_invStatus.today;
	d = BcdToBin(g_clockBcd[4]);
	if (d > 0 && d <= 31) {
		likely_g_energyDaily[d - 1] = v;
		b[0] = v;
		b[1] = (unsigned)v >> 8;
		Eeprom_Write(b, 0xD0 + (d - 1) * 2, 2);
		Eeprom_Write(b, 0xD0 + (d - 1) * 2 + 0x4000, 2);
	}
	t = g_invStatus.today + likely_g_pvEnergyMonthBase;
	m = BcdToBin(g_clockBcd[5]);
	if (m > 0 && m <= 12) {
		likely_g_energyMonthly[m - 1] = t;
		b[0] = t;
		b[1] = (unsigned)t >> 8;
		b[2] = 0;
		b[3] = 0;
		Eeprom_Write(b, 0x10E + (m - 1) * 4, 4);
		Eeprom_Write(b, 0x10E + (m - 1) * 4 + 0x4000, 4);
	}
	t = g_invStatus.today + likely_g_pvEnergyYearBase;
	likely_g_energyYearly[0] = t;
	b[0] = t;
	b[1] = (unsigned)t >> 8;
	b[2] = 0;
	b[3] = 0;
	EeRec13F_Save(b);
}
