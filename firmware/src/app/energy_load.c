/* 0x3DFF4 - load the five energy blocks (EEPROM 0x2200 + 40 i, mirror + 0x4000): a block whose
 * copy cannot be read (+1) or has a bad checksum (+10) is taken from the mirror; when both fail
 * it is cleared, stamped with today's date and written back to both. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u32 v[8]; u32 date; u32 sum; } EBlk_t;
extern EBlk_t g_energyStats[5];
extern u8 g_energyLoadErr[5];
extern u8 g_energyBlk2Buf[40];   /* 0x10004D10 */
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern u32 g_energyStatsDate;   /* 0x2007C14C */
extern u8 Eeprom_Read(void *dst, u16 addr, u16 len);
extern int Eeprom_Write(const void *src, u16 addr, u16 len);
extern u32 SumWords(const u32 *p, int8_t n);

#define BLK_RESET(i) \
	g_energyStats[i].v[0] = 0; \
	g_energyStats[i].v[1] = 0; \
	g_energyStats[i].v[2] = 0; \
	g_energyStats[i].v[3] = 0; \
	g_energyStats[i].v[4] = 0; \
	g_energyStats[i].v[5] = 0; \
	g_energyStats[i].v[6] = 0; \
	g_energyStats[i].v[7] = 0; \
	g_energyStats[i].date = g_clockBcd[6] << 24 | g_clockBcd[5] << 16 | g_clockBcd[3] << 8 | g_clockBcd[4]; \
	g_energyStats[i].sum = SumWords((u32 *)&g_energyStats[i], 9); \
	Eeprom_Write(&g_energyStats[i], 0x2200 + i * 40, 40); \
	Eeprom_Write(&g_energyStats[i], 0x2200 + i * 40 + 0x4000, 40)

void Energy_Load(void)
{
	u8 i;

	Eeprom_Read(g_energyBlk2Buf, 0x2250, 40);
	for (i = 0; i < 5; i++) {
		if (Eeprom_Read(&g_energyStats[i], 0x2200 + i * 40, 40)) {
			g_energyLoadErr[i]++;
			if (Eeprom_Read(&g_energyStats[i], 0x2200 + i * 40 + 0x4000, 40)) {
				g_energyLoadErr[i]++;
				BLK_RESET(i);
			} else if (SumWords((u32 *)&g_energyStats[i], 9) != g_energyStats[i].sum) {
				g_energyLoadErr[i] += 10;
				BLK_RESET(i);
			}
		} else if (SumWords((u32 *)&g_energyStats[i], 9) != g_energyStats[i].sum) {
			g_energyLoadErr[i] += 10;
			if (Eeprom_Read(&g_energyStats[i], 0x2200 + i * 40 + 0x4000, 40)) {
				g_energyLoadErr[i]++;
				BLK_RESET(i);
			} else if (SumWords((u32 *)&g_energyStats[i], 9) != g_energyStats[i].sum) {
				g_energyLoadErr[i] += 10;
				BLK_RESET(i);
			}
		}
	}
	g_energyStatsDate = g_energyStats[0].date;
}
