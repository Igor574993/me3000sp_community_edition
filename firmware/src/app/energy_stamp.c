/* 0x49B8C - stamp the five energy blocks (EEPROM 0x2200 + 40 n) with the date and checksum and,
 * unless a save is in progress, save a copy of each (with the 0x4000 backup). */
#include <stdint.h>
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/util.h"
#include "me3k/clock.h"


void EnergyStats_StampAll(void)
{
	uint8_t i;
	for (i = 0; i < 5; i++) {
		g_energyStats[i].date = (g_clockBcd.year << 24) | (g_clockBcd.month << 16) | (g_clockBcd.wday << 8) | g_clockBcd.day;
		g_energyStats[i].sum = SumWords(&g_energyStats[i], 9);
		if (g_energySaveBusy == 0) {
			g_energySaveBusy = 1;
			MemCopy16(&g_energyBlkCopy[i], &g_energyStats[i], 32);
			g_energyBlkCopy[i].date = g_energyStats[i].date;
			g_energyBlkCopy[i].sum = SumWords(&g_energyBlkCopy[i], 9);
			Eeprom_Write(&g_energyBlkCopy[i], EE_ENERGY_REC(i), EE_ENERGY_REC_SIZE);
			Eeprom_Write(&g_energyBlkCopy[i], EE_ENERGY_REC(i) + EE_MIRROR, EE_ENERGY_REC_SIZE);
			g_energySaveBusy = 0;
		}
	}
}
