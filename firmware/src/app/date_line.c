/* 0x1E490: "20YY-MM-DD        hh:mm:ss" from the BCD clock g_clockBcd on text row 8. */
#include <stdint.h>
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/clock.h"
#include "me3k/ce.h"   /* CE_MODIFIED: CE_DEBUG_BUILD */

void Home_DrawDateLine(void)
{
	uint8_t g[27];
	uint8_t i;
	g[0] = 2;
	g[1] = 0;
	g[2] = g_clockBcd.year >> 4;
	g[3] = g_clockBcd.year & 0xF;
	g[4] = GLYPH_MINUS;
	g[5] = g_clockBcd.month >> 4;
	g[6] = g_clockBcd.month & 0xF;
	g[7] = GLYPH_MINUS;
	g[8] = g_clockBcd.day >> 4;
	g[9] = g_clockBcd.day & 0xF;
	g[10] = GLYPH_BLANK;
	g[11] = GLYPH_BLANK;
	g[12] = GLYPH_BLANK;
	g[13] = GLYPH_BLANK;
	g[14] = GLYPH_BLANK;
	g[15] = GLYPH_BLANK;
	g[16] = GLYPH_BLANK;
	g[17] = GLYPH_BLANK;
	g[18] = g_clockBcd.hour >> 4;
	g[19] = g_clockBcd.hour & 0xF;
	g[20] = GLYPH_COLON;
	g[21] = g_clockBcd.min >> 4;
	g[22] = g_clockBcd.min & 0xF;
	g[23] = GLYPH_COLON;
	g[24] = g_clockBcd.sec >> 4;
	g[25] = g_clockBcd.sec & 0xF;
	g[26] = GLYPH_BLANK;
	for (i = 0; i < 27; i++)
	{
#ifdef CE_DEBUG_BUILD
		/* CE_MODIFIED: a build with a developer option (CE_DEBUG_BUILD, me3k/ce.h) says "DBG" between
		 * the date and the time, so that nobody takes it for a release. A normal build is unchanged. */
		if (i >= 12 && i <= 14)
			continue;
#endif
		LCD_PutGlyph(i, 8, g[i]);
	}
#ifdef CE_DEBUG_BUILD
	LCD_DrawText(12, 8, "DBG", 0);
#else
	/* CE_MODIFIED: a normal build shows "CE<version>" in the gap for the first minute of the home
	 * screen after a start (gcc/port/ce_banner.c); the original's blanks are drawn first */
	CE_DateLineVersion();
#endif
}
