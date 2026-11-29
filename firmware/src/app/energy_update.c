/* 0x395E0 - energy bookkeeping at midnight: month/year sums of the daily PV, then the day /
 * month / year / total blocks of g_energyStats (10 words each: 8 counters, BCD date stamp,
 * checksum) add the running counters s[0..7] and are saved to EEPROM 0x2228.. (mirror 0x6228..) */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

extern struct { struct { u8 f0 : 3; u8 ilinkUp : 1; u8 f4 : 4; } b0; } g_sysFlags;
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern u16 likely_g_energyDaily[31];
extern u32 likely_g_pvEnergyMonthBase, likely_g_pvEnergyYearBase, g_energyStatsDate;   /* 0x2007C14C 0x2007C130 0x2007C134 */
extern u32 g_energyStats[50];
extern void EnergyDate_SetToday(void), Energy_ClearToday(void), LastDateStamp_SetNow(void);   /* 0x1C594 0x1C5BC 0x4F958 */
extern u8 BcdToBin(u8 b);
extern u8 Bcd_IncN(u8 *p, u8 n);
extern u32 SumWords(const u32 *p, int8_t n);
extern int Eeprom_Write(const void *src, u16 addr, u16 len);

#define STAMP (g_clockBcd[6] << 24 | g_clockBcd[5] << 16 | g_clockBcd[3] << 8 | d)

/* NO BIN MATCH, SAME EFFECT (Energy_Update): same size; the s[k] += s[i] runs use add r1,r0 in the original and add r0,r1 here (result register) */
void Energy_Update(void)
{
	u8 d;

	EnergyDate_SetToday();
	if (g_sysFlags.b0.ilinkUp)
		LastDateStamp_SetNow();
	Energy_ClearToday();
	d = BcdToBin(g_clockBcd[4]);
	if (d > 1 && d <= 31) {
		likely_g_pvEnergyMonthBase += likely_g_energyDaily[d - 2];
		likely_g_pvEnergyYearBase += likely_g_energyDaily[d - 2];
	}
	d = g_clockBcd[4];
	Bcd_IncN(&d, 1);
	g_energyStatsDate = STAMP;
	g_energyStats[10] += g_energyStats[0];
	g_energyStats[11] += g_energyStats[1];
	g_energyStats[12] += g_energyStats[2];
	g_energyStats[13] += g_energyStats[3];
	g_energyStats[14] += g_energyStats[4];
	g_energyStats[15] += g_energyStats[5];
	g_energyStats[16] += g_energyStats[6];
	g_energyStats[17] += g_energyStats[7];
	g_energyStats[18] = STAMP;
	g_energyStats[19] = SumWords(&g_energyStats[10], 9);
	Eeprom_Write(&g_energyStats[10], 0x2228, 40);
	Eeprom_Write(&g_energyStats[10], 0x6228, 40);
	g_energyStats[20] += g_energyStats[0];
	g_energyStats[21] += g_energyStats[1];
	g_energyStats[22] += g_energyStats[2];
	g_energyStats[23] += g_energyStats[3];
	g_energyStats[24] += g_energyStats[4];
	g_energyStats[25] += g_energyStats[5];
	g_energyStats[26] += g_energyStats[6];
	g_energyStats[27] += g_energyStats[7];
	g_energyStats[28] = STAMP;
	g_energyStats[29] = SumWords(&g_energyStats[20], 9);
	Eeprom_Write(&g_energyStats[20], 0x2250, 40);
	Eeprom_Write(&g_energyStats[20], 0x6250, 40);
	g_energyStats[30] += g_energyStats[0];
	g_energyStats[31] += g_energyStats[1];
	g_energyStats[32] += g_energyStats[2];
	g_energyStats[33] += g_energyStats[3];
	g_energyStats[34] += g_energyStats[4];
	g_energyStats[35] += g_energyStats[5];
	g_energyStats[36] += g_energyStats[6];
	g_energyStats[37] += g_energyStats[7];
	g_energyStats[38] = STAMP;
	g_energyStats[39] = SumWords(&g_energyStats[30], 9);
	Eeprom_Write(&g_energyStats[30], 0x2278, 40);
	Eeprom_Write(&g_energyStats[30], 0x6278, 40);
	g_energyStats[40] += g_energyStats[0];
	g_energyStats[41] += g_energyStats[1];
	g_energyStats[42] += g_energyStats[2];
	g_energyStats[43] += g_energyStats[3];
	g_energyStats[44] += g_energyStats[4];
	g_energyStats[45] += g_energyStats[5];
	g_energyStats[46] += g_energyStats[6];
	g_energyStats[47] += g_energyStats[7];
	g_energyStats[48] = STAMP;
	g_energyStats[49] = SumWords(&g_energyStats[40], 9);
	Eeprom_Write(&g_energyStats[40], 0x22A0, 40);
	Eeprom_Write(&g_energyStats[40], 0x62A0, 40);
}

