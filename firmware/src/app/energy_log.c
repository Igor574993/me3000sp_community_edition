/* 0x4A5A8 - energy logging, once a second while g_stateFlags +5 bit 0 is set: hourly PV (odd
 * minutes, :58), daily (minute % 5 == 4, :50), monthly (:47) and yearly (:45) records to EEPROM,
 * running sums, the three EEPROM saves of the minute cycle and every 15 minutes the energy delta
 * to the SD card CSV files (daily :10, monthly :20, yearly :40). */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u32 v[6]; } Energy6_t;   /* pv, sell, buy, load, charge, discharge */

extern struct { u8 b[5]; struct { u8 logOn : 1; u8 f1 : 7; } b5; } g_stateFlags;   /* 0x100014B0 */
extern u8 g_energySnapValid;
extern u32 g_energyStats[6];
extern u32 g_energyStatsAtStart[6];   /* 0x10000FB4 */
extern Energy6_t g_energyDelta;
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern struct { u8 b[0x32]; u16 x32; u8 c[0x1E]; u16 x52; u16 x54; } g_invStatus;   /* 0x100014D6 */
extern u16 likely_g_pvEnergyHoursSum;   /* 0x2007C12C */
extern u32 likely_g_pvEnergyMonthBase, likely_g_pvEnergyYearBase, likely_g_pvEnergyTotalBase, g_energyTotalBBase, g_energyTotalCBase;   /* 0x2007C130 0x2007C134 0x2007C138 0x2007C13C 0x2007C140 */
extern u32 likely_g_pvEnergyTotal, g_energyTotalB, g_energyTotalC, maybe_g_pvEnergyTodaySaved;   /* 0x2007C114 0x2007C11C 0x2007C124 0x2007C144 */
extern u16 likely_g_energyHourly[24];
extern u16 likely_g_energyDaily[31];
extern u32 likely_g_energyMonthly[12];
extern u32 likely_g_energyYearly[20];
extern u8 BcdToBin(u8 b);
extern int Eeprom_Write(const void *src, u16 addr, u16 len);
extern void EeRec13F_Save(u8 *b), likely_PvEnergyTotal_Save(void), Ee19B_Save(void), EnergyTotalC_Save(void);   /* 0x4FFC4 0x4FF34 */
extern void maybe_PvEnergyTodaySaved_Save(void);   /* 0x50054 */
extern int likely_EnergyCsv_AddDay(Energy6_t e), likely_EnergyCsv_AddMonth(Energy6_t e), likely_EnergyCsv_AddYear(Energy6_t e);

#define SNAP() \
	g_energyStatsAtStart[0] = g_energyStats[4]; \
	g_energyStatsAtStart[2] = g_energyStats[2]; \
	g_energyStatsAtStart[1] = g_energyStats[3]; \
	g_energyStatsAtStart[3] = g_energyStats[5]; \
	g_energyStatsAtStart[4] = g_energyStats[1]; \
	g_energyStatsAtStart[5] = g_energyStats[0]
#define DELTA(d, s) g_energyDelta.v[d] = g_energyStats[s] > g_energyStatsAtStart[d] ? g_energyStats[s] - g_energyStatsAtStart[d] : 0

void likely_EnergyLog_Tick(void)
{
	u8 b[4] = {0};
	u32 sum;
	int min;
	u16 v;
	u8 hour;
	int day;
	int mon;

	if (!g_stateFlags.b5.logOn)
		return;
	if (!g_energySnapValid) {
		g_energySnapValid = 1;
		SNAP();
	}
	min = BcdToBin(g_clockBcd[1]);
	hour = BcdToBin(g_clockBcd[2]);
	if (min % 2 == 1 && g_clockBcd[0] == 0x58) {
		if (g_invStatus.x32 > likely_g_pvEnergyHoursSum) {
			v = g_invStatus.x32 - likely_g_pvEnergyHoursSum;
			if (g_clockBcd[1] == 0x59)
				likely_g_pvEnergyHoursSum = g_invStatus.x32;
		} else {
			v = 0;
		}
		hour = BcdToBin(g_clockBcd[2]);
		if (hour < 24) {
			likely_g_energyHourly[hour] = v;
			b[0] = v;
			b[1] = (unsigned)v >> 8;
			Eeprom_Write(b, 0xA0 + hour * 2, 2);
			Eeprom_Write(b, 0xA0 + hour * 2 + 0x4000, 2);
		}
	}
	if (g_clockBcd[1] == 0x59 && g_clockBcd[0] >= 0x58)
		likely_g_pvEnergyHoursSum = g_invStatus.x32;
	if (min % 5 == 4 && g_clockBcd[0] == 0x50) {
		v = g_invStatus.x32;
		day = BcdToBin(g_clockBcd[4]);
		if (day > 0 && day <= 31) {
			likely_g_energyDaily[day - 1] = v;
			b[0] = v;
			b[1] = (unsigned)v >> 8;
			Eeprom_Write(b, 0xD0 + (day - 1) * 2, 2);
			Eeprom_Write(b, 0xD0 + (day - 1) * 2 + 0x4000, 2);
		}
	}
	if (min % 5 == 4 && g_clockBcd[0] == 0x47) {
		sum = g_invStatus.x32 + likely_g_pvEnergyMonthBase;
		mon = BcdToBin(g_clockBcd[5]);
		if (mon > 0 && mon <= 12) {
			likely_g_energyMonthly[mon - 1] = sum;
			b[0] = sum;
			b[1] = sum >> 8;
			b[2] = sum >> 16;
			b[3] = sum >> 24;
			Eeprom_Write(b, 0x10E + (mon - 1) * 4, 4);
			Eeprom_Write(b, 0x10E + (mon - 1) * 4 + 0x4000, 4);
		}
	}
	if (min % 5 == 4 && g_clockBcd[0] == 0x45) {
		sum = g_invStatus.x32 + likely_g_pvEnergyYearBase;
		likely_g_energyYearly[0] = sum;
		b[0] = sum;
		b[1] = sum >> 8;
		b[2] = sum >> 16;
		b[3] = sum >> 24;
		EeRec13F_Save(b);
	}
	sum = g_invStatus.x32 + likely_g_pvEnergyTotalBase;
	likely_g_pvEnergyTotal = sum;
	if (min % 12 == 11 && g_clockBcd[0] == 0x38)
		likely_PvEnergyTotal_Save();
	sum = g_invStatus.x52 + g_energyTotalBBase;
	g_energyTotalB = sum;
	if (min % 12 == 9 && g_clockBcd[0] == 0x28)
		Ee19B_Save();
	sum = g_invStatus.x54 + g_energyTotalCBase;
	g_energyTotalC = sum;
	if (min % 12 == 7 && g_clockBcd[0] == 0x18)
		EnergyTotalC_Save();
	if (min % 15 == 8 && g_clockBcd[0] == 0x10) {
		DELTA(0, 4);
		DELTA(2, 2);
		DELTA(1, 3);
		DELTA(3, 5);
		DELTA(4, 1);
		DELTA(5, 0);
		SNAP();
		likely_EnergyCsv_AddDay(g_energyDelta);
		maybe_g_pvEnergyTodaySaved = g_invStatus.x32;
		maybe_PvEnergyTodaySaved_Save();
	}
	if (min % 15 == 10 && g_clockBcd[0] == 0x20)
		likely_EnergyCsv_AddMonth(g_energyDelta);
	if (min % 15 == 12 && g_clockBcd[0] == 0x40)
		likely_EnergyCsv_AddYear(g_energyDelta);
}
