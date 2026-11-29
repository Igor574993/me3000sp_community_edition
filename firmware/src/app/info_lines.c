/* Information list lines (0x1F718..0x1FBD7): one text label from a 10-language table and a BCD
 * number drawn with LCD_PutGlyph on row g_msgRow, which then moves to the next row. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define s16 int16_t

extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern void LCD_PutGlyph(u8 col, u8 row, u8 idx);
extern void BinToBcd16(u8 *dst, u16 *v);

typedef struct {
	u8 b0[0x36];
	s16 f36;          /* +0x36 */
	u8 b38[0x18];
	s16 f50;          /* +0x50 */
	u8 b52[0x0A];
	s16 f5c;          /* +0x5C */
} Status14d6_t;
extern Status14d6_t g_invStatus;   /* 0x100014D6 */
extern u8 g_bcdScratch[2];   /* 0x10000E38 */
extern u8 g_msgRow;   /* 0x2007C213 */
extern u8 g_language;
extern volatile u8 g_menuSel;
extern const char *g_unk_2007df48[], *g_unk_2007df70[], *g_unk_2007df98[], *g_txtStatusMsgs[];   /* 0x2007DFC0 */
extern const char *g_unk_2007def8[];
extern u16 g_unk_1000152c, g_battSocMin;

#define HI(x) ((x) & 0xF0) >> 4

/* 0x1F718 - |f5c| / 10 as "d.dd" + 2 unit glyphs at column 4, row 5 */
void Info_DrawF5c(void)
{
	u16 v;
	u8 col, row;
	row = 5;
	col = 4;
	if (g_invStatus.f5c >= 0)
		v = g_invStatus.f5c;
	else
		v = -g_invStatus.f5c;
	v = v / 10;
	BinToBcd16(g_bcdScratch, &v);
	LCD_PutGlyph(col++, row, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(col++, row, 0x0A);
	LCD_PutGlyph(col++, row, HI(g_bcdScratch[0]));
	LCD_PutGlyph(col++, row, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(col++, row, 0x36);
	LCD_PutGlyph(col++, row, 0x28);
}

/* "dd.dd" + unit 0x12 at columns 0x14.. */
#define LINE_DD_DD(v) \
	BinToBcd16(g_bcdScratch, &v); \
	LCD_DrawText(0, g_msgRow, TEXT[g_language], 0); \
	if (g_bcdScratch[1] & 0xF0) \
		LCD_PutGlyph(0x14, g_msgRow, HI(g_bcdScratch[1])); \
	else \
		LCD_PutGlyph(0x14, g_msgRow, 0x0D); \
	LCD_PutGlyph(0x15, g_msgRow, g_bcdScratch[1] & 0xF); \
	LCD_PutGlyph(0x16, g_msgRow, 0x0A); \
	LCD_PutGlyph(0x17, g_msgRow, HI(g_bcdScratch[0])); \
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF); \
	LCD_PutGlyph(0x19, g_msgRow, 0x12); \
	g_msgRow++;

/* 0x1F7C4 - positive part of f50 */
void Info_DrawF50Pos(void)
{
	u16 v;
	if (g_invStatus.f50 < 0)
		v = 0;
	else
		v = g_invStatus.f50;
#define TEXT g_unk_2007df48
	LINE_DD_DD(v)
#undef TEXT
}

/* 0x1F894 - negative part of f50 */
void Info_DrawF50Neg(void)
{
	u16 v;
	if (g_invStatus.f50 < 0)
		v = -g_invStatus.f50;
	else
		v = 0;
#define TEXT g_unk_2007df70
	LINE_DD_DD(v)
#undef TEXT
}

/* 0x1F9E4 - temperature f36, "-dd" (limited to 99) and the degree sign */
void Info_DrawTempF36(void)
{
	u16 v;
	if (g_invStatus.f36 < 0)
		v = -g_invStatus.f36;
	else
		v = g_invStatus.f36;
	if (v > 99)
		v = 99;
	BinToBcd16(g_bcdScratch, &v);
	LCD_DrawText(0, g_msgRow, g_unk_2007df98[g_language], 0);
	if (g_invStatus.f36 < 0)
		LCD_PutGlyph(0x15, g_msgRow, 0x0B);
	LCD_PutGlyph(0x16, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x17, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_DrawText(0x18, g_msgRow, "\xA1\xE6", 0);
	g_msgRow++;
}

/* 0x1FA98 - "ddd.d%" (the line only with g_menuSel == 1) */
void Info_DrawPctSel1(void)
{
	BinToBcd16(g_bcdScratch, &g_unk_1000152c);
	LCD_DrawText(0, g_msgRow, g_unk_2007def8[g_language], 0);
	if (g_bcdScratch[1] & 0xF0)
		LCD_PutGlyph(0x14, g_msgRow, HI(g_bcdScratch[1]));
	LCD_PutGlyph(0x15, g_msgRow, g_bcdScratch[1] & 0xF);
	LCD_PutGlyph(0x16, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x17, g_msgRow, 0x0A);
	if (g_menuSel != 1)
		return;
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, 0x27);
	LCD_PutGlyph(0x1A, g_msgRow, 0x0D);
	g_msgRow++;
}

/* 0x1FB5C - battery SOC "1dd" + '%' (0x49) */
void Info_DrawSoc(void)
{
	BinToBcd16(g_bcdScratch, &g_battSocMin);
	LCD_DrawText(0, g_msgRow, g_txtStatusMsgs[g_language], 0);
	if (g_bcdScratch[1])
		LCD_PutGlyph(0x16, g_msgRow, 1);
	if (g_bcdScratch[1] || (g_bcdScratch[0] & 0xF0))
		LCD_PutGlyph(0x17, g_msgRow, HI(g_bcdScratch[0]));
	LCD_PutGlyph(0x18, g_msgRow, g_bcdScratch[0] & 0xF);
	LCD_PutGlyph(0x19, g_msgRow, 0x49);
	g_msgRow++;
}