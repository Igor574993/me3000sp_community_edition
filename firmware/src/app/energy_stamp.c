/* 0x49B8C - stamp the five energy blocks (EEPROM 0x2200 + 40 n) with the date and checksum and,
 * unless a save is in progress, save a copy of each (with the 0x4000 backup). */
#include <stdint.h>

#define u8  uint8_t
#define u32 uint32_t

typedef struct { u32 total; u32 v[7]; u32 date; u32 sum; } EnergyBlk_t;
extern EnergyBlk_t g_energyStats[5];
extern EnergyBlk_t g_energyBlkCopy[5];   /* 0x100052F4 */
extern u8 g_energySaveBusy;              /* 0x1000001C */
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern u32 SumWords(const void *p, int8_t n);
extern void MemCopy16(void *dst, const void *src, uint16_t n);
extern u8 Eeprom_Write(const void *src, uint16_t addr, uint16_t len);

void EnergyStats_StampAll(void)
{
	u8 i;
	for (i = 0; i < 5; i++) {
		g_energyStats[i].date = (g_clockBcd[6] << 24) | (g_clockBcd[5] << 16) | (g_clockBcd[3] << 8) | g_clockBcd[4];
		g_energyStats[i].sum = SumWords(&g_energyStats[i], 9);
		if (g_energySaveBusy == 0) {
			g_energySaveBusy = 1;
			MemCopy16(&g_energyBlkCopy[i], &g_energyStats[i], 32);
			g_energyBlkCopy[i].date = g_energyStats[i].date;
			g_energyBlkCopy[i].sum = SumWords(&g_energyBlkCopy[i], 9);
			Eeprom_Write(&g_energyBlkCopy[i], 0x2200 + i * 40, 40);
			Eeprom_Write(&g_energyBlkCopy[i], 0x2200 + i * 40 + 0x4000, 40);
			g_energySaveBusy = 0;
		}
	}
}
