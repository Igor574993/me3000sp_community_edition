/* Auto test detail lines, 0x1EFB8..: for one test stage, its threshold and trip time on display rows
 * 3..4, like "81>.S1 ff.ffHz ttt0ms". Tests: 81> over-frequency, 81< under-frequency, 59
 * over-voltage, 27 under-voltage. The parameter k is the stage shown after ".S": 1 or 2; the
 * frequency tests also have k = 3, the second stage-2 step (AutoTest_Step 13 / 19: the stage-2
 * threshold with a longer trip time). */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/lcd.h"
#include "me3k/util.h"
#include "me3k/settings.h"

#define G(c, i) LCD_PutGlyph((c), 2, (i));
#define BE16(p, o) (((p)[(o)] << 8) | (p)[(o) + 1])

#define DETAIL81(name, x, o1, o2, gb, o3, c3) \
void name(uint8_t k) \
{ \
	uint16_t v; \
	LCD_FillRow13(3); \
	LCD_FillRow13(4); \
	G(0, 8) G(1, 1) G(2, x) G(3, GLYPH_S) G(4, k) G(5, GLYPH_COLON) \
	if (k == 1) \
		v = BE16(g_autoTestFreqLimits, o1); \
	else if (k == 2) \
		v = BE16(g_autoTestFreqLimits, o2); \
	else \
		v = BE16(g_autoTestFreqLimits, o2); \
	BinToBcd16(g_bcdScratch, &v); \
	G(6, (g_bcdScratch[1] & 0xF0) >> 4) G(7, g_bcdScratch[1] & 0xF) G(8, GLYPH_DOT) \
	G(9, (g_bcdScratch[0] & 0xF0) >> 4) G(10, g_bcdScratch[0] & 0xF) G(11, GLYPH_H) G(12, GLYPH_LOWER_Z) \
	G(13, GLYPH_BLANK) \
	if (k == 2 && g_countryCode == COUNTRY_CEI021_EXTERNAL) \
	{ \
		G(14, GLYPH_BLANK) G(15, gb) G(16, GLYPH_LOWER_S) G(17, GLYPH_BLANK) \
	} \
	else \
	{ \
		if (k == 1) \
			v = BE16(g_autoTestFreqLimits, o3); \
		else if (k == 2) \
			v = 10; \
		else \
			v = c3; \
		v = v * 10; \
		BinToBcd16(g_bcdScratch, &v); \
		if (g_bcdScratch[1] & 0xF0) \
		{ \
			G(14, (g_bcdScratch[1] & 0xF0) >> 4) G(15, g_bcdScratch[1] & 0xF) \
		} \
		else \
		{ \
			G(14, GLYPH_BLANK) \
			if (g_bcdScratch[1] & 0xF) \
			{ \
				G(15, g_bcdScratch[1] & 0xF) \
			} \
			else \
			{ \
				G(15, GLYPH_BLANK) \
			} \
		} \
		G(16, (g_bcdScratch[0] & 0xF0) >> 4) G(17, g_bcdScratch[0] & 0xF) G(18, GLYPH_LOWER_M) \
		G(19, GLYPH_LOWER_S) \
	} \
}

/* 0x1EFB8 - detail line of test 81> (over-frequency), stage k: threshold (Hz), trip time (ms). */
DETAIL81(AutoTest_Detail81Over, GLYPH_GREATER, ATLIM_OVER_S1, ATLIM_OVER_S2, 1, ATLIM_OVER_S1_TIME, 100)
/* 0x1F1B4 - detail line of test 81< (under-frequency), stage k: threshold (Hz), trip time (ms). */
DETAIL81(AutoTest_Detail81Under, GLYPH_LESS, ATLIM_UNDER_S1, ATLIM_UNDER_S2, 4, ATLIM_UNDER_S1_TIME, 400)

/* detail line of a voltage test, 59 or 27 (the digits d1 d2), stage k: threshold (V) and trip time */
#define DETAIL27(name, d1, d2, v1a, v1b, v2a, v2b) \
void name(uint8_t k) \
{ \
	uint16_t v; \
	LCD_FillRow13(3); \
	LCD_FillRow13(4); \
	G(0, d1) G(1, d2) G(2, GLYPH_DOT) G(3, GLYPH_S) G(4, k) G(5, GLYPH_COLON) \
	if (k == 1) \
		v = v1a; \
	else \
		v = v1b; \
	BinToBcd16(g_bcdScratch, &v); \
	if (g_bcdScratch[1] & 0xF0) \
	{ \
		G(6, (g_bcdScratch[1] & 0xF0) >> 4) \
	} \
	else \
	{ \
		G(6, GLYPH_BLANK) \
	} \
	G(7, g_bcdScratch[1] & 0xF) G(8, (g_bcdScratch[0] & 0xF0) >> 4) G(9, GLYPH_DOT) \
	G(10, g_bcdScratch[0] & 0xF) G(11, GLYPH_V) G(12, GLYPH_BLANK) \
	if (k == 1) \
		v = v2a; \
	else \
		v = v2b; \
	v = v * 10; \
	BinToBcd16(g_bcdScratch, &v); \
	if (g_bcdScratch[1] & 0xF0) \
	{ \
		G(13, (g_bcdScratch[1] & 0xF0) >> 4) G(14, g_bcdScratch[1] & 0xF) \
	} \
	else \
	{ \
		G(13, GLYPH_BLANK) \
		if (g_bcdScratch[1] & 0xF) \
		{ \
			G(14, g_bcdScratch[1] & 0xF) \
		} \
		else \
		{ \
			G(14, GLYPH_BLANK) \
		} \
	} \
	G(15, (g_bcdScratch[0] & 0xF0) >> 4) G(16, g_bcdScratch[0] & 0xF) G(17, GLYPH_LOWER_M) \
	G(18, GLYPH_LOWER_S) \
}

/* 0x1F3B0 - detail line of test 59 (over-voltage), stage k: threshold (V), trip time (ms). */
DETAIL27(AutoTest_Detail59, 5, 9, BE16(g_autoTestVoltLimits, ATLIM_OVER_10MIN), BE16(g_autoTestVoltLimits, ATLIM_OVER_S2), 90,
	BE16(g_autoTestVoltLimits, ATLIM_OVER_S2_TIME))
/* 0x1F560 - detail line of test 27 (under-voltage), stage k: threshold (V), trip time (ms). */
DETAIL27(AutoTest_Detail27, 2, 7, BE16(g_autoTestVoltLimits, ATLIM_UNDER_S1), BE16(g_autoTestVoltLimits, ATLIM_UNDER_S2),
	BE16(g_autoTestVoltLimits, ATLIM_UNDER_S1_TIME),
	BE16(g_autoTestVoltLimits, ATLIM_UNDER_S2_TIME))
/* 0x21400 - draw "ff.ffHz ttt0ms"-style line at (col,row): f / 100 Hz, t in 10 ms with blank
 * leading digits */
void AutoTest_DrawFreqLine(uint8_t col, uint8_t row, uint16_t f, uint16_t t)
{
	BinToBcd16(g_bcdScratch, &f);
	LCD_PutGlyph(col++, row, (g_bcdScratch[1] & 0xF0) >> 4);
	LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(col++, row, GLYPH_DOT);
	LCD_PutGlyph(col++, row, (g_bcdScratch[0] & 0xF0) >> 4);
	LCD_PutGlyph(col++, row, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(col++, row, GLYPH_H);
	LCD_PutGlyph(col++, row, GLYPH_LOWER_Z);
	LCD_PutGlyph(col++, row, GLYPH_BLANK);
	BinToBcd16(g_bcdScratch, &t);
	if (g_bcdScratch[1] & 0xF0) {
		LCD_PutGlyph(col++, row, (g_bcdScratch[1] & 0xF0) >> 4);
		LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
	} else {
		LCD_PutGlyph(col++, row, GLYPH_BLANK);
		if (g_bcdScratch[1] & 0xF)
			LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
		else
			LCD_PutGlyph(col++, row, GLYPH_BLANK);
	}
	LCD_PutGlyph(col++, row, (g_bcdScratch[0] & 0xF0) >> 4);
	LCD_PutGlyph(col++, row, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(col++, row, GLYPH_LOWER_M);
	LCD_PutGlyph(col++, row, GLYPH_LOWER_S);
	LCD_PutGlyph(col++, row, GLYPH_BLANK);
	LCD_PutGlyph(col++, row, GLYPH_BLANK);
	LCD_PutGlyph(col++, row, GLYPH_BLANK);
	LCD_PutGlyph(col++, row, GLYPH_BLANK);
}

/* 0x21588 - draw "vvv.vV ttt0ms"-style line at (col,row): v / 10 V (blank leading digit) */
void AutoTest_DrawVoltLine(uint8_t col, uint8_t row, uint16_t v, uint16_t t)
{
	BinToBcd16(g_bcdScratch, &v);
	if (g_bcdScratch[1] & 0xF0)
		LCD_PutGlyph(col++, row, (g_bcdScratch[1] & 0xF0) >> 4);
	else
		LCD_PutGlyph(col++, row, GLYPH_BLANK);
	LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(col++, row, (g_bcdScratch[0] & 0xF0) >> 4);
	LCD_PutGlyph(col++, row, GLYPH_DOT);
	LCD_PutGlyph(col++, row, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(col++, row, GLYPH_V);
	LCD_PutGlyph(col++, row, GLYPH_BLANK);
	BinToBcd16(g_bcdScratch, &t);
	if (g_bcdScratch[1] & 0xF0) {
		LCD_PutGlyph(col++, row, (g_bcdScratch[1] & 0xF0) >> 4);
		LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
	} else {
		LCD_PutGlyph(col++, row, GLYPH_BLANK);
		if (g_bcdScratch[1] & 0xF)
			LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
		else
			LCD_PutGlyph(col++, row, GLYPH_BLANK);
	}
	LCD_PutGlyph(col++, row, (g_bcdScratch[0] & 0xF0) >> 4);
	LCD_PutGlyph(col++, row, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(col++, row, GLYPH_LOWER_M);
	LCD_PutGlyph(col++, row, GLYPH_LOWER_S);
	LCD_PutGlyph(col++, row, GLYPH_BLANK);
	LCD_PutGlyph(col++, row, GLYPH_BLANK);
	LCD_PutGlyph(col++, row, GLYPH_BLANK);
	LCD_PutGlyph(col++, row, GLYPH_BLANK);
}
