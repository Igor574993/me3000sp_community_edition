/* Auto test detail lines, 0x1EFB8..: "81>.S1 / 81<.S2 ..." threshold and trip time lines. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

extern void LCD_FillRow13(uint32_t row);
extern void LCD_PutGlyph(u8 col, u8 row, u8 idx);
extern void BinToBcd16(u8 *dst, u16 *v);

extern u8 likely_g_autoTestFreqLimits[], g_bcdScratch[2];   /* 0x10000DE8 0x10000E38 */
extern u8 g_countryCode;

#define G(c, i) LCD_PutGlyph((c), 2, (i));
#define BE16(p, o) (((p)[(o)] << 8) | (p)[(o) + 1])

#define DETAIL81(name, x, o1, o2, gb, o3, c3) \
void name(u8 k) \
{ \
	u16 v; \
	LCD_FillRow13(3); \
	LCD_FillRow13(4); \
	G(0, 8) G(1, 1) G(2, x) G(3, 0x24) G(4, k) G(5, 0x0C) \
	if (k == 1) \
		v = BE16(likely_g_autoTestFreqLimits, o1); \
	else if (k == 2) \
		v = BE16(likely_g_autoTestFreqLimits, o2); \
	else \
		v = BE16(likely_g_autoTestFreqLimits, o2); \
	BinToBcd16(g_bcdScratch, &v); \
	G(6, (g_bcdScratch[1] & 0xF0) >> 4) G(7, g_bcdScratch[1] & 0xF) G(8, 0x0A) \
	G(9, (g_bcdScratch[0] & 0xF0) >> 4) G(10, g_bcdScratch[0] & 0xF) G(11, 0x19) G(12, 0x45) \
	G(13, 0x0D) \
	if (k == 2 && g_countryCode == 0x17) \
	{ \
		G(14, 0x0D) G(15, gb) G(16, 0x3E) G(17, 0x0D) \
	} \
	else \
	{ \
		if (k == 1) \
			v = BE16(likely_g_autoTestFreqLimits, o3); \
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
			G(14, 0x0D) \
			if (g_bcdScratch[1] & 0xF) \
			{ \
				G(15, g_bcdScratch[1] & 0xF) \
			} \
			else \
			{ \
				G(15, 0x0D) \
			} \
		} \
		G(16, (g_bcdScratch[0] & 0xF0) >> 4) G(17, g_bcdScratch[0] & 0xF) G(18, 0x38) \
		G(19, 0x3E) \
	} \
}

/* 0x1EFB8 / 0x1F1B4 - test 81>.S<k> / 81<.S<k>: threshold (Hz) and trip time */
DETAIL81(AutoTest_Detail81oS1, 0x47, 2, 6, 1, 4, 100)
DETAIL81(AutoTest_Detail81uS1, 0x48, 10, 14, 4, 12, 400)

/* test 59.S<k> / 27.S<k> detail: threshold (V) and trip time */
#define DETAIL27(name, d1, d2, v1a, v1b, v2a, v2b) \
void name(u8 k) \
{ \
	u16 v; \
	LCD_FillRow13(3); \
	LCD_FillRow13(4); \
	G(0, d1) G(1, d2) G(2, 0x0A) G(3, 0x24) G(4, k) G(5, 0x0C) \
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
		G(6, 0x0D) \
	} \
	G(7, g_bcdScratch[1] & 0xF) G(8, (g_bcdScratch[0] & 0xF0) >> 4) G(9, 0x0A) \
	G(10, g_bcdScratch[0] & 0xF) G(11, 0x27) G(12, 0x0D) \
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
		G(13, 0x0D) \
		if (g_bcdScratch[1] & 0xF) \
		{ \
			G(14, g_bcdScratch[1] & 0xF) \
		} \
		else \
		{ \
			G(14, 0x0D) \
		} \
	} \
	G(15, (g_bcdScratch[0] & 0xF0) >> 4) G(16, g_bcdScratch[0] & 0xF) G(17, 0x38) \
	G(18, 0x3E) \
}

extern u8 likely_g_autoTestVoltLimits[];   /* 0x10000DC8 */

/* 0x1F3B0 / 0x1F560 */
DETAIL27(AutoTest_Detail27S1, 5, 9, BE16(likely_g_autoTestVoltLimits, 0x12), BE16(likely_g_autoTestVoltLimits, 6), 90, BE16(likely_g_autoTestVoltLimits, 8))
DETAIL27(AutoTest_Detail27S2, 2, 7, BE16(likely_g_autoTestVoltLimits, 0x0A), BE16(likely_g_autoTestVoltLimits, 0x0E), BE16(likely_g_autoTestVoltLimits, 0x0C),
	BE16(likely_g_autoTestVoltLimits, 0x10))
/* 0x21400 - draw "ff.ffHz ttt0ms"-style line at (col,row): f / 100 Hz, t in 10 ms with blank
 * leading digits */
void likely_AutoTest_DrawFreqLine(u8 col, u8 row, u16 f, u16 t)
{
	BinToBcd16(g_bcdScratch, &f);
	LCD_PutGlyph(col++, row, (g_bcdScratch[1] & 0xF0) >> 4);
	LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(col++, row, 0x0A);
	LCD_PutGlyph(col++, row, (g_bcdScratch[0] & 0xF0) >> 4);
	LCD_PutGlyph(col++, row, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(col++, row, 0x19);
	LCD_PutGlyph(col++, row, 0x45);
	LCD_PutGlyph(col++, row, 0x0D);
	BinToBcd16(g_bcdScratch, &t);
	if (g_bcdScratch[1] & 0xF0) {
		LCD_PutGlyph(col++, row, (g_bcdScratch[1] & 0xF0) >> 4);
		LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
	} else {
		LCD_PutGlyph(col++, row, 0x0D);
		if (g_bcdScratch[1] & 0xF)
			LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
		else
			LCD_PutGlyph(col++, row, 0x0D);
	}
	LCD_PutGlyph(col++, row, (g_bcdScratch[0] & 0xF0) >> 4);
	LCD_PutGlyph(col++, row, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(col++, row, 0x38);
	LCD_PutGlyph(col++, row, 0x3E);
	LCD_PutGlyph(col++, row, 0x0D);
	LCD_PutGlyph(col++, row, 0x0D);
	LCD_PutGlyph(col++, row, 0x0D);
	LCD_PutGlyph(col++, row, 0x0D);
}

/* 0x21588 - draw "vvv.vV ttt0ms"-style line at (col,row): v / 10 V (blank leading digit) */
void likely_AutoTest_DrawVoltLine(u8 col, u8 row, u16 v, u16 t)
{
	BinToBcd16(g_bcdScratch, &v);
	if (g_bcdScratch[1] & 0xF0)
		LCD_PutGlyph(col++, row, (g_bcdScratch[1] & 0xF0) >> 4);
	else
		LCD_PutGlyph(col++, row, 0x0D);
	LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(col++, row, (g_bcdScratch[0] & 0xF0) >> 4);
	LCD_PutGlyph(col++, row, 0x0A);
	LCD_PutGlyph(col++, row, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(col++, row, 0x27);
	LCD_PutGlyph(col++, row, 0x0D);
	BinToBcd16(g_bcdScratch, &t);
	if (g_bcdScratch[1] & 0xF0) {
		LCD_PutGlyph(col++, row, (g_bcdScratch[1] & 0xF0) >> 4);
		LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
	} else {
		LCD_PutGlyph(col++, row, 0x0D);
		if (g_bcdScratch[1] & 0xF)
			LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
		else
			LCD_PutGlyph(col++, row, 0x0D);
	}
	LCD_PutGlyph(col++, row, (g_bcdScratch[0] & 0xF0) >> 4);
	LCD_PutGlyph(col++, row, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(col++, row, 0x38);
	LCD_PutGlyph(col++, row, 0x3E);
	LCD_PutGlyph(col++, row, 0x0D);
	LCD_PutGlyph(col++, row, 0x0D);
	LCD_PutGlyph(col++, row, 0x0D);
	LCD_PutGlyph(col++, row, 0x0D);
}
