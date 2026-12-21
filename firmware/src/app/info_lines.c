/* Information list lines (0x1F718..0x1FBD7): one text label from a 10-language table and a BCD
 * number drawn with LCD_PutGlyph on row g_msgRow, which then moves to the next row. */
#include <stdint.h>
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/battery.h"
#include "me3k/settings.h"
#include "me3k/inv_status.h"

#define HI(x) ((x) & 0xF0) >> 4

/* 0x1F718 - inverter power (|invPower| / 10) as "d.dd" kW at column 4, row 5 */
void Info_DrawInvPower(void)
{
	uint16_t v;
	uint8_t col, row;
	row = 5;
	col = 4;
	if (g_invStatus.invPower >= 0)
		v = g_invStatus.invPower;
	else
		v = -g_invStatus.invPower;
	v = v / 10;
	BinToBcd16(g_bcdScratch, &v);
	LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(col++, row, GLYPH_DOT);
	LCD_PutGlyph(col++, row, HI(g_bcdScratch[0]));
	LCD_PutGlyph(col++, row, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(col++, row, GLYPH_LOWER_K);
	LCD_PutGlyph(col++, row, GLYPH_W);
}

/* "dd.dd" + unit 0x12 at columns 0x14.. */
#define LINE_DD_DD(v) \
	BinToBcd16(g_bcdScratch, &v); \
	LCD_DrawText(0, g_msgRow, TEXT[g_language], 0); \
	if (g_bcdScratch[1] & 0xF0) \
		LCD_PutGlyph(0x14, g_msgRow, HI(g_bcdScratch[1])); \
	else \
		LCD_PutGlyph(0x14, g_msgRow, GLYPH_BLANK); \
	LCD_PutGlyph(0x15, g_msgRow, g_bcdScratch[1] & 0xF); \
	LCD_PutGlyph(0x16, g_msgRow, GLYPH_DOT); \
	LCD_PutGlyph(0x17, g_msgRow, HI(g_bcdScratch[0])); \
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF); \
	LCD_PutGlyph(0x19, g_msgRow, GLYPH_A); \
	g_msgRow++;

/* 0x1F7C4 - "Batt Chrg Cur:" line: the positive part of battI */
void Info_DrawChargeCurrent(void)
{
	uint16_t v;
	if (g_invStatus.battI < 0)
		v = 0;
	else
		v = g_invStatus.battI;
#define TEXT g_txtInfoChargeI
	LINE_DD_DD(v)
#undef TEXT
}

/* 0x1F894 - "Batt DisChrg Cur:" line: the negative part of battI */
void Info_DrawDischargeCurrent(void)
{
	uint16_t v;
	if (g_invStatus.battI < 0)
		v = -g_invStatus.battI;
	else
		v = 0;
#define TEXT g_txtInfoDischargeI
	LINE_DD_DD(v)
#undef TEXT
}

/* 0x1F9E4 - "Batt Temp:" line: battTempC, "-dd" (limited to 99) and the degree sign */
void Info_DrawBattTemp(void)
{
	uint16_t v;
	if (g_invStatus.battTempC < 0)
		v = -g_invStatus.battTempC;
	else
		v = g_invStatus.battTempC;
	if (v > 99)
		v = 99;
	BinToBcd16(g_bcdScratch, &v);
	LCD_DrawText(0, g_msgRow, g_txtInfoBattTemp[g_language], 0);
	if (g_invStatus.battTempC < 0)
		LCD_PutGlyph(0x15, g_msgRow, GLYPH_MINUS);
	LCD_PutGlyph(0x16, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x17, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_DrawText(0x18, g_msgRow, "\xA1\xE6", 0);
	g_msgRow++;
}

/* 0x1FA98 - "Batt(V):" line, ddd.d V (only with g_menuSel == 1) */
void Info_DrawBattVoltage(void)
{
	BinToBcd16(g_bcdScratch, &g_invStatus.battV);
	LCD_DrawText(0, g_msgRow, g_txtInfoBattV[g_language], 0);
	if (g_bcdScratch[1] & 0xF0)
		LCD_PutGlyph(0x14, g_msgRow, HI(g_bcdScratch[1]));
	LCD_PutGlyph(0x15, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x16, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x17, g_msgRow, GLYPH_DOT);
	if (g_menuSel != HOMEPAGE_VALUES)
		return;
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, GLYPH_V);
	LCD_PutGlyph(0x1A, g_msgRow, GLYPH_BLANK);
	g_msgRow++;
}

/* 0x1FB5C - battery SOC "1dd" + '%' (0x49) */
void Info_DrawSoc(void)
{
	BinToBcd16(g_bcdScratch, &g_invStatus.soc);
	LCD_DrawText(0, g_msgRow, g_txtStatusMsgs[0][g_language], 0);
	if (g_bcdScratch[1])
		LCD_PutGlyph(0x16, g_msgRow, 1);
	if (g_bcdScratch[1] || (g_bcdScratch[0] & 0xF0))
		LCD_PutGlyph(0x17, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, GLYPH_PERCENT);
	g_msgRow++;
}