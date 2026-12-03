/* 0x395E0 - energy bookkeeping at midnight: month/year sums of the daily PV, then the day /
 * month / year / total blocks of g_energyStats (10 words each: 8 counters, BCD date stamp,
 * checksum) add the running counters s[0..7] and are saved to EEPROM 0x2228.. (mirror 0x6228..) */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/util.h"
#include "me3k/sys_flags.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t


#define STAMP (g_clockBcd[6] << 24 | g_clockBcd[5] << 16 | g_clockBcd[3] << 8 | d)

/* NO BIN MATCH, SAME EFFECT (Energy_Update): same size; the s[k] += s[i] runs use add r1,r0 in the original and add r0,r1 here (result register) */
void Energy_Update(void)
{
	u8 d;

	EnergyDate_SetToday();
	if (g_sysFlags.b0.dspAlive)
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

