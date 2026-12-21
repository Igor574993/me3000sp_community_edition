/* Home screen value lines 0x201E0..0x20AFF: PV, load and grid power, grid voltage, current and
 * frequency, EPS voltage; the country name and the EPS mode text. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
#include "me3k/inv_status.h"

/* 0x201E0 - PV power (|pvPower|) in kW at (4, 2) */
void Info_DrawPvPower(void)
{
	uint16_t v;
	uint8_t row, col;
	row = 2;
	col = 4;
	if (g_invStatus.pvPower >= 0)
		v = g_invStatus.pvPower;
	else
		v = -g_invStatus.pvPower;
	g_numEdit.max = 999;
	g_numEdit.min = 0;
	g_numEdit.dec = 2;
	v = v / 10;
	if (v >= 1000)
	{
		v = v / 10;
		g_numEdit.dec--;
	}
	g_numEdit.value = v;
	NumEdit_Step(col, row, 5, "kW");
}

/* 0x20250 - load power (positive part of loadPower) in kW at (0x11, 5) */
void Info_DrawLoadPower(void)
{
	uint16_t v;
	uint8_t row, col;
	row = 5;
	col = 0x11;
	if (g_invStatus.loadPower >= 0)
		v = g_invStatus.loadPower;
	else
		v = 0;
	g_numEdit.max = 999;
	g_numEdit.min = 0;
	g_numEdit.dec = 2;
	v = v / 10;
	if (v >= 1000)
	{
		v = v / 10;
		g_numEdit.dec--;
	}
	g_numEdit.value = v;
	NumEdit_Step(col, row, 5, "kW");
}

/* 0x202B8 - append the country name */
void Info_AppendCountry(char *buf)
{
	if (g_countryCode == COUNTRY_CHINA && g_language == LANG_CHINESE)
		strcat(buf, "\xD6\xD0\xB9\xFA");
	else if (g_countryCode < COUNTRY_COUNT)
		strcat(buf, g_txtCountries[g_countryCode]);
	else
		strcat(buf, g_txtInvalidCountry[g_language]);
}

/* 0x20318 - "Enabled  5s" */
void Info_DrawEnabled5s(char *buf)
{
	if (g_epsMode == SETTING_ON)
		sprintf(buf, "%s  %ds", g_txtEnabled[0][g_language], g_epsChangeoverTime);
	else
		sprintf(buf, "%s  %ds", g_txtEnabled[1][g_language], g_epsChangeoverTime);
}

#define HI(x) ((x) & 0xF0) >> 4

/* 0x20370 - "EPS(V):" line, ddd.d V (Modbus register 0x216) */
void Info_DrawEpsVoltage(void)
{
	BinToBcd16(g_bcdScratch, &g_mbReg0216_EpsV);
	LCD_DrawText(0, g_msgRow, g_txtInfoEpsV[g_language], 0);
	if (g_bcdScratch[1] & 0xF0)
		LCD_PutGlyph(0x14, g_msgRow, HI(g_bcdScratch[1]));
	if (g_bcdScratch[1])
		LCD_PutGlyph(0x15, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x16, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x17, g_msgRow, GLYPH_DOT);
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, GLYPH_V);
	LCD_PutGlyph(0x1A, g_msgRow, GLYPH_BLANK);
	g_msgRow++;
}
/* 0x208C0 - "Frequency:" line, dd.dd Hz */
void Info_DrawGridFreq(void)
{
	BinToBcd16(g_bcdScratch, &g_invStatus.gridFreq);
	LCD_DrawText(0, g_msgRow, g_txtInfoGridFreq[g_language], 0);
	LCD_PutGlyph(0x13, g_msgRow, HI(g_bcdScratch[1]));
	LCD_PutGlyph(0x14, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x15, g_msgRow, GLYPH_DOT);
	LCD_PutGlyph(0x16, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x17, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x18, g_msgRow, GLYPH_H);
	LCD_PutGlyph(0x19, g_msgRow, GLYPH_LOWER_Z);
	g_msgRow++;
}

/* 0x20968 - "Grid(A):" line, dd.dd A */
void Info_DrawGridCurrent(void)
{
	BinToBcd16(g_bcdScratch, &g_invStatus.gridI);
	LCD_DrawText(0, g_msgRow, g_txtInfoGridI[g_language], 0);
	if (g_bcdScratch[1] & 0xF0)
		LCD_PutGlyph(0x14, g_msgRow, HI(g_bcdScratch[1]));
	LCD_PutGlyph(0x15, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x16, g_msgRow, GLYPH_DOT);
	LCD_PutGlyph(0x17, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, GLYPH_A);
	g_msgRow++;
}

/* 0x20A10 - grid power (|gridPower|) in kW at (0x11, 2) */
void Info_DrawGridPower(void)
{
	uint16_t v;
	uint8_t row, col;
	row = 2;
	col = 0x11;
	if (g_invStatus.gridPower >= 0)
		v = g_invStatus.gridPower;
	else
		v = -g_invStatus.gridPower;
	g_numEdit.max = 999;
	g_numEdit.min = 0;
	g_numEdit.dec = 2;
	v = v / 10;
	if (v >= 1000)
	{
		v = v / 10;
		g_numEdit.dec--;
	}
	g_numEdit.value = v;
	NumEdit_Step(col, row, 5, "kW");
}

/* 0x20A7C - "Grid(V):" line, ddd.d V */
void Info_DrawGridVoltage(void)
{
	BinToBcd16(g_bcdScratch, &g_invStatus.gridV);
	LCD_DrawText(0, g_msgRow, g_txtInfoGridV[g_language], 0);
	if (g_bcdScratch[1] & 0xF0)
		LCD_PutGlyph(0x14, g_msgRow, HI(g_bcdScratch[1]));
	if (g_bcdScratch[1])
		LCD_PutGlyph(0x15, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x16, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x17, g_msgRow, GLYPH_DOT);
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, GLYPH_V);
	LCD_PutGlyph(0x1A, g_msgRow, GLYPH_BLANK);
	g_msgRow++;
}