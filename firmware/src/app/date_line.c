/* 0x1E490: "20YY-MM-DD        hh:mm:ss" from the BCD clock g_clockBcd on text row 8. */
#include <stdint.h>

#define u8 uint8_t

extern void LCD_PutGlyph(u8 col, u8 row, u8 idx);
extern u8 g_clockBcd[7];   /* 0x2007C0A6 BCD {sec, min, hour, wday, mday, mon, year} */

void Home_DrawDateLine(void)
{
	u8 g[27];
	u8 i;
	g[0] = 2;
	g[1] = 0;
	g[2] = g_clockBcd[6] >> 4;
	g[3] = g_clockBcd[6] & 0xF;
	g[4] = 0x0B;
	g[5] = g_clockBcd[5] >> 4;
	g[6] = g_clockBcd[5] & 0xF;
	g[7] = 0x0B;
	g[8] = g_clockBcd[4] >> 4;
	g[9] = g_clockBcd[4] & 0xF;
	g[10] = 0x0D;
	g[11] = 0x0D;
	g[12] = 0x0D;
	g[13] = 0x0D;
	g[14] = 0x0D;
	g[15] = 0x0D;
	g[16] = 0x0D;
	g[17] = 0x0D;
	g[18] = g_clockBcd[2] >> 4;
	g[19] = g_clockBcd[2] & 0xF;
	g[20] = 0x0C;
	g[21] = g_clockBcd[1] >> 4;
	g[22] = g_clockBcd[1] & 0xF;
	g[23] = 0x0C;
	g[24] = g_clockBcd[0] >> 4;
	g[25] = g_clockBcd[0] & 0xF;
	g[26] = 0x0D;
	for (i = 0; i < 27; i++)
		LCD_PutGlyph(i, 8, g[i]);
}
