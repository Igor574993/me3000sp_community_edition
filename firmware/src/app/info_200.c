/* Information screen helpers 0x201E0..0x20367: power values through the number editor,
 * country name and EPS mode text. */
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

#define u8  uint8_t
#define u16 uint16_t
#define s16 int16_t



/* 0x201E0 - |f5a| in kW at (4, 2) */
void Info_DrawKwAbsF5a(void)
{
	u16 v;
	u8 row, col;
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

/* 0x20250 - positive f5e in kW at (0x11, 5) */
void Info_DrawKwPosF5e(void)
{
	u16 v;
	u8 row, col;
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
	if (g_countryCode == 10 && g_language == 0)
		strcat(buf, "\xD6\xD0\xB9\xFA");
	else if (g_countryCode < 0x82)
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

extern u8 g_bcdScratch[2];   /* 0x10000E38 */
#define HI(x) ((x) & 0xF0) >> 4

/* 0x20370 - "ddd.d%" line */
void Info_DrawPctLine(void)
{
	BinToBcd16(g_bcdScratch, &g_unk_10001568);
	LCD_DrawText(0, g_msgRow, g_unk_2007de58[g_language], 0);
	if (g_bcdScratch[1] & 0xF0)
		LCD_PutGlyph(0x14, g_msgRow, HI(g_bcdScratch[1]));
	if (g_bcdScratch[1])
		LCD_PutGlyph(0x15, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x16, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x17, g_msgRow, 0x0A);
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, 0x27);
	LCD_PutGlyph(0x1A, g_msgRow, 0x0D);
	g_msgRow++;
}
/* 0x208C0 - "dd.dd" + 0x19 0x45 (Hz) from f1c */
void Info_DrawHzF1c(void)
{
	BinToBcd16(g_bcdScratch, &g_invStatus.gridFreq);
	LCD_DrawText(0, g_msgRow, g_unk_2007ded0[g_language], 0);
	LCD_PutGlyph(0x13, g_msgRow, HI(g_bcdScratch[1]));
	LCD_PutGlyph(0x14, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x15, g_msgRow, 0x0A);
	LCD_PutGlyph(0x16, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x17, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x18, g_msgRow, 0x19);
	LCD_PutGlyph(0x19, g_msgRow, 0x45);
	g_msgRow++;
}

/* 0x20968 - "dd.dd" + unit 0x12 from f20 */
void Info_DrawF20(void)
{
	BinToBcd16(g_bcdScratch, &g_invStatus.gridI);
	LCD_DrawText(0, g_msgRow, g_unk_2007dea8[g_language], 0);
	if (g_bcdScratch[1] & 0xF0)
		LCD_PutGlyph(0x14, g_msgRow, HI(g_bcdScratch[1]));
	LCD_PutGlyph(0x15, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x16, g_msgRow, 0x0A);
	LCD_PutGlyph(0x17, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, 0x12);
	g_msgRow++;
}

/* 0x20A10 - |f18| in kW at (0x11, 2) */
void Info_DrawKwAbsF18(void)
{
	u16 v;
	u8 row, col;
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

/* 0x20A7C - "ddd.d%" line from f1e */
void Info_DrawPctF1e(void)
{
	BinToBcd16(g_bcdScratch, &g_invStatus.gridV);
	LCD_DrawText(0, g_msgRow, g_unk_2007de80[g_language], 0);
	if (g_bcdScratch[1] & 0xF0)
		LCD_PutGlyph(0x14, g_msgRow, HI(g_bcdScratch[1]));
	if (g_bcdScratch[1])
		LCD_PutGlyph(0x15, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x16, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x17, g_msgRow, 0x0A);
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, 0x27);
	LCD_PutGlyph(0x1A, g_msgRow, 0x0D);
	g_msgRow++;
}