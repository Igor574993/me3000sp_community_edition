/* 0x3DFF4 - load the five energy blocks (EEPROM 0x2200 + 40 i, mirror + 0x4000): a block whose
 * copy cannot be read (+1) or has a bad checksum (+10) is taken from the mirror; when both fail
 * it is cleared, stamped with today's date and written back to both. */
#include <stdint.h>
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/util.h"
#include "me3k/clock.h"

#define BLK_RESET(i) \
	g_energyStats[i].v[0] = 0; \
	g_energyStats[i].v[1] = 0; \
	g_energyStats[i].v[2] = 0; \
	g_energyStats[i].v[3] = 0; \
	g_energyStats[i].v[4] = 0; \
	g_energyStats[i].v[5] = 0; \
	g_energyStats[i].v[6] = 0; \
	g_energyStats[i].v[7] = 0; \
	g_energyStats[i].date = g_clockBcd.year << 24 | g_clockBcd.month << 16 | g_clockBcd.wday << 8 | g_clockBcd.day; \
	g_energyStats[i].sum = SumWords(&g_energyStats[i], 9); \
	Eeprom_Write(&g_energyStats[i], EE_ENERGY_REC(i), EE_ENERGY_REC_SIZE); \
	Eeprom_Write(&g_energyStats[i], EE_ENERGY_REC(i) + EE_MIRROR, EE_ENERGY_REC_SIZE)

void Energy_Load(void)
{
	uint8_t i;

	Eeprom_Read(g_energyBlk2Buf, EE_ENERGY_REC(ENERGYREC_MONTH), EE_ENERGY_REC_SIZE);
	for (i = 0; i < 5; i++) {
		if (Eeprom_Read(&g_energyStats[i], EE_ENERGY_REC(i), EE_ENERGY_REC_SIZE)) {
			g_energyLoadErr[i]++;
			if (Eeprom_Read(&g_energyStats[i], EE_ENERGY_REC(i) + EE_MIRROR, EE_ENERGY_REC_SIZE)) {
				g_energyLoadErr[i]++;
				BLK_RESET(i);
			} else if (SumWords(&g_energyStats[i], 9) != g_energyStats[i].sum) {
				g_energyLoadErr[i] += 10;
				BLK_RESET(i);
			}
		} else if (SumWords(&g_energyStats[i], 9) != g_energyStats[i].sum) {
			g_energyLoadErr[i] += 10;
			if (Eeprom_Read(&g_energyStats[i], EE_ENERGY_REC(i) + EE_MIRROR, EE_ENERGY_REC_SIZE)) {
				g_energyLoadErr[i]++;
				BLK_RESET(i);
			} else if (SumWords(&g_energyStats[i], 9) != g_energyStats[i].sum) {
				g_energyLoadErr[i] += 10;
				BLK_RESET(i);
			}
		}
	}
	g_energyStatsDate = g_energyStats[ENERGYREC_TODAY].date;
}
