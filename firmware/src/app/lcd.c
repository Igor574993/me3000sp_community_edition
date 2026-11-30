/* LCD bus and controller access (8080-style write cycle).
 * LCD_BusWrite (0x4B20C) is in this file: LCD_WriteCmd / LCD_WriteData only match when armcc
 * knows it leaves r3 alone (push {lr}, parameter kept in r3).
 * Data D0 P4.29, D1 P4.28, D2 P1.16, D3 P1.17, D4 P1.14, D5 P1.15, D6 P1.9, D7 P1.10.
 * P0.7 = A0 (0 command, 1 data), P0.6 = /RD (held high), P1.0 = /CS, P1.8 = /WR. */
#include "LPC17xx.h"
#include "menu.h"
#include "me3k_enums.h"

void LCD_BusWrite(uint8_t d)
{
	if (d & 0x01) LPC_GPIO4->FIOSET |= 1 << 29; else LPC_GPIO4->FIOCLR |= 1 << 29;
	if (d & 0x02) LPC_GPIO4->FIOSET |= 1 << 28; else LPC_GPIO4->FIOCLR |= 1 << 28;
	if (d & 0x04) LPC_GPIO1->FIOSET |= 1 << 16; else LPC_GPIO1->FIOCLR |= 1 << 16;
	if (d & 0x08) LPC_GPIO1->FIOSET |= 1 << 17; else LPC_GPIO1->FIOCLR |= 1 << 17;
	if (d & 0x10) LPC_GPIO1->FIOSET |= 1 << 14; else LPC_GPIO1->FIOCLR |= 1 << 14;
	if (d & 0x20) LPC_GPIO1->FIOSET |= 1 << 15; else LPC_GPIO1->FIOCLR |= 1 << 15;
	if (d & 0x40) LPC_GPIO1->FIOSET |= 1 << 9;  else LPC_GPIO1->FIOCLR |= 1 << 9;
	if (d & 0x80) LPC_GPIO1->FIOSET |= 1 << 10; else LPC_GPIO1->FIOCLR |= 1 << 10;
}

void LCD_WriteCmd(uint8_t c)
{
	LPC_GPIO0->FIOCLR |= 1 << 7;
	LPC_GPIO1->FIOSET |= 1 << 8;
	LPC_GPIO0->FIOSET |= 1 << 6;
	LPC_GPIO1->FIOCLR |= 1 << 0;
	LCD_BusWrite(c);
	LPC_GPIO1->FIOCLR |= 1 << 8;
	LPC_GPIO1->FIOSET |= 1 << 8;
	LPC_GPIO1->FIOSET |= 1 << 0;
}

void LCD_WriteData(uint8_t d)
{
	LPC_GPIO0->FIOSET |= 1 << 7;
	LPC_GPIO1->FIOSET |= 1 << 8;
	LPC_GPIO0->FIOSET |= 1 << 6;
	LPC_GPIO1->FIOCLR |= 1 << 0;
	LCD_BusWrite(d);
	LPC_GPIO1->FIOCLR |= 1 << 8;
	LPC_GPIO1->FIOSET |= 1 << 8;
	LPC_GPIO1->FIOSET |= 1 << 0;
}

#define u8  uint8_t

typedef struct {
	u8 rows[16];
	u8 code;
} Glyph8x16_t;


extern const Glyph8x16_t g_font8x16[];   /* 0x61856, 74 glyphs */
extern const u8 g_glyph16[];             /* 0x61D73: 8x16 bitmaps [idx * 16 + row] */
extern const u8 g_icon_63E33[];          /* 37 rows x 24 px */
extern const u8 g_icon_63F86[];          /* 28 rows x 24 px */
extern const u8 g_icon_640CE[];          /*  7 rows x 8 px */
extern const u8 g_icon_640D5[];          /*  7 rows x 8 px */
extern const u8 g_icon_640F4[];          /* 40 rows x 24 px */
extern const u8 g_icon_6416C[];          /* 78 rows x 48 px */
extern u8 g_lcdColOffset;                /* 0x2007E150 */

extern void SoftDelay(uint32_t n);

void LCD_PutCharInv(u8 col, u8 row, u8 ch);
void LCD_Put8Inv(u8 b);

/* Window = columns x0..x1 (3-pixel units, after g_lcdColOffset), rows y0..y1, then memory write */
#define LCD_WINDOW(x0, x1, y0, y1) \
	LCD_WriteCmd(0x2A); \
	LCD_WriteData((g_lcdColOffset + (x0)) / 240); \
	LCD_WriteData((g_lcdColOffset + (x0)) % 240); \
	LCD_WriteData((g_lcdColOffset + (x1)) / 240); \
	LCD_WriteData((g_lcdColOffset + (x1)) % 240); \
	LCD_WriteCmd(0x2B); \
	LCD_WriteData(0); \
	LCD_WriteData(y0); \
	LCD_WriteData(0); \
	LCD_WriteData(y1); \
	LCD_WriteCmd(0x2C)

/* 3 pixels -> one data byte, 2 bits per pixel */
void LCD_Put3(u8 v)
{
	switch (v) {
	case 0: LCD_WriteData(0x00); break;
	case 1: LCD_WriteData(0x03); break;
	case 2: LCD_WriteData(0x18); break;
	case 3: LCD_WriteData(0x1B); break;
	case 4: LCD_WriteData(0xC0); break;
	case 5: LCD_WriteData(0xC3); break;
	case 6: LCD_WriteData(0xD8); break;
	case 7: LCD_WriteData(0xDB); break;
	default: LCD_WriteData(0x00);
	}
}

/* 8 pixels -> 3 data bytes (the last pixel triple has only 2 real pixels) */
void LCD_Put8(u8 b)
{
	LCD_Put3((b & 0xE0) >> 5);
	LCD_Put3((b >> 2) & 7);
	LCD_Put3((b << 1) & 7);
}

void LCD_PutChar(u8 col, u8 row, u8 ch)
{
	u8 i = 0;
	int n = 74;
	const Glyph8x16_t *g = g_font8x16;
	u8 j, x, y, yEnd;

	while (i++ < n) {
		if (g->code != ch) {
			g++;
			continue;
		}
		x = col * 3;
		y = row * 17;
		yEnd = y + 16;
		for (j = 0; j < 16; j++) {
			LCD_WriteCmd(0x2A);
			LCD_WriteData((g_lcdColOffset + x) / 240);
			LCD_WriteData((g_lcdColOffset + x) % 240);
			LCD_WriteData((g_lcdColOffset + 8) / 240);
			LCD_WriteData((g_lcdColOffset + 8) % 240);
			LCD_WriteCmd(0x2B);
			LCD_WriteData(0);
			LCD_WriteData(y);
			LCD_WriteData(0);
			LCD_WriteData(yEnd);
			LCD_WriteCmd(0x2C);
			LCD_Put8(g->rows[j]);
			y++;
		}
		break;
	}
}

void LCD_TextCentered(u8 row, const char *s)
{
	u8 len = 0;
	u8 col;
	const char *p = s;

	while (*p) {
		p++;
		len++;
	}
	if (len >= 30)
		return;
	col = (30 - len) / 2 - 1;
	p = s;
	while (*p) {
		LCD_PutChar(col++, row, *p);
		p++;
	}
}

void LCD_Text(u8 col, u8 row, const char *s)
{
	const char *p = s;

	while (*p) {
		LCD_PutChar(col++, row, *p);
		p++;
	}
}

void LCD_Put16(u8 hi, u8 lo)
{
	u8 v;

	LCD_Put3((hi & 0xE0) >> 5);
	LCD_Put3((hi >> 2) & 7);
	v = hi << 1;
	v &= 6;
	if (lo & 0x80)
		v |= 1;
	LCD_Put3(v);
	LCD_Put3((lo >> 4) & 7);
	LCD_Put3((lo >> 1) & 7);
	LCD_Put3((lo << 2) & 4);
}

void LCD_Put16Inv(u8 hi, u8 lo)
{
	u8 v;

	LCD_Put3(~(hi >> 5) & 7);
	LCD_Put3(~(hi >> 2) & 7);
	v = hi << 1;
	v &= 6;
	if (lo & 0x80)
		v |= 1;
	LCD_Put3(~v & 7);
	LCD_Put3(~(lo >> 4) & 7);
	LCD_Put3(~(lo >> 1) & 7);
	LCD_Put3(~(lo << 2) & 7);
}

/* 24 pixels from 3 bytes */
void LCD_Put24(u8 a, u8 b, u8 c)
{
	u8 v, t;

	LCD_Put3((a & 0xE0) >> 5);
	LCD_Put3((a >> 2) & 7);
	v = a << 1;
	v &= 6;
	if (b & 0x80)
		v |= 1;
	LCD_Put3(v);
	LCD_Put3((b >> 4) & 7);
	LCD_Put3((b >> 1) & 7);
	v = b << 2;
	v &= 4;
	t = (c & 0xC0) >> 6;
	v |= t;
	LCD_Put3(v);
	LCD_Put3((c >> 3) & 7);
	LCD_Put3(c & 7);
}

/* 32 pixels from 4 bytes */
void LCD_Put32(u8 a, u8 b, u8 c, u8 d)
{
	u8 v, t;

	LCD_Put3((a & 0xE0) >> 5);
	LCD_Put3((a >> 2) & 7);
	v = a << 1;
	v &= 6;
	if (b & 0x80)
		v |= 1;
	LCD_Put3(v);
	LCD_Put3((b >> 4) & 7);
	LCD_Put3((b >> 1) & 7);
	v = b << 2;
	v &= 4;
	t = (c & 0xC0) >> 6;
	v |= t;
	LCD_Put3(v);
	LCD_Put3((c >> 3) & 7);
	LCD_Put3(c & 7);
	LCD_Put3((d & 0xE0) >> 5);
	LCD_Put3((d >> 2) & 7);
	LCD_Put3((d << 1) & 7);
}

/* string with the character at index sel drawn inverted (cursor) */
void LCD_TextSel(u8 col, u8 row, const char *s, u8 sel)
{
	const char *p = s;
	u8 i = 0;

	while (*p) {
		if (i++ == sel)
			LCD_PutCharInv(col++, row, *p);
		else
			LCD_PutChar(col++, row, *p);
		p++;
	}
}

/* 24-pixel wide image, 41 rows */
void LCD_Image24(u8 x, u8 y, const u8 *img)
{
	u8 i, j, a, b, c;

	for (i = 0; i < 41; i++) {
		LCD_WINDOW(x, 0x4F, y, 0x9F);
		for (j = 0; j < 1; j++) {
			a = img[i * 3 + j * 3];
			b = img[i * 3 + j * 3 + 1];
			c = img[i * 3 + j * 3 + 2];
			LCD_Put24(a, b, c);
		}
		y++;
	}
}

void LCD_Icon63E33(u8 x, u8 y)
{
	u8 i, j, a, b, c;

	for (i = 0; i < 37; i++) {
		LCD_WINDOW(x, 0x4F, y, 0x9F);
		for (j = 0; j < 1; j++) {
			a = g_icon_63E33[i * 3 + j * 3];
			b = g_icon_63E33[i * 3 + j * 3 + 1];
			c = g_icon_63E33[i * 3 + j * 3 + 2];
			LCD_Put24(a, b, c);
		}
		y++;
	}
}

void LCD_Icon6416C(u8 x, u8 y)
{
	u8 i, j, a, b, c;

	for (i = 0; i < 78; i++) {
		LCD_WINDOW(x, 0x4F, y, 0x9F);
		for (j = 0; j < 2; j++) {
			a = g_icon_6416C[i * 6 + j * 3];
			b = g_icon_6416C[i * 6 + j * 3 + 1];
			c = g_icon_6416C[i * 6 + j * 3 + 2];
			LCD_Put24(a, b, c);
		}
		y++;
	}
}

void LCD_Icon640F4(u8 x, u8 y)
{
	u8 i, j, a, b, c;

	for (i = 0; i < 40; i++) {
		LCD_WINDOW(x, 0x4F, y, 0x9F);
		for (j = 0; j < 1; j++) {
			a = g_icon_640F4[i * 3 + j * 3];
			b = g_icon_640F4[i * 3 + j * 3 + 1];
			c = g_icon_640F4[i * 3 + j * 3 + 2];
			LCD_Put24(a, b, c);
		}
		y++;
	}
}

/* 56-pixel solid line, 1 row */
void LCD_Bar56(u8 x, u8 y)
{
	u8 i, j, d;

	for (i = 0; i < 1; i++) {
		LCD_WINDOW(x, 0x4F, y, 0x9F);
		for (j = 0; j < 7; j++) {
			d = 0xFF;
			LCD_Put8(d);
		}
		y++;
	}
}

/* 8x16 bitmap g_glyph16[idx] at text column/row */
void LCD_PutGlyph(u8 col, u8 row, u8 idx)
{
	u8 j, y, x, yEnd;

	x = col * 3;
	y = row * 17;
	yEnd = y + 16;
	for (j = 0; j < 16; j++) {
		LCD_WINDOW(x, 8, y, yEnd);
		LCD_Put8(g_glyph16[idx * 16 + j]);
		y++;
	}
}

void LCD_PutCharInv(u8 col, u8 row, u8 ch)
{
	u8 i = 0;
	int n = 74;
	const Glyph8x16_t *g = g_font8x16;
	u8 j, x, y, yEnd;

	while (i++ < n) {
		if (g->code != ch) {
			g++;
			continue;
		}
		x = col * 3;
		y = row * 17;
		yEnd = y + 16;
		for (j = 0; j < 16; j++) {
			LCD_WINDOW(x, 8, y, yEnd);
			LCD_Put8Inv(g->rows[j]);
			y++;
		}
		break;
	}
}

void LCD_PutGlyphInv(u8 col, u8 row, u8 idx)
{
	u8 j, y, x, yEnd;

	x = col * 3;
	y = row * 17;
	yEnd = y + 16;
	for (j = 0; j < 16; j++) {
		LCD_WINDOW(x, 8, y, yEnd);
		LCD_Put8Inv(g_glyph16[idx * 16 + j]);
		y++;
	}
}

/* 32-pixel wide image, 15 rows */
void LCD_Image32(u8 x, u8 y, const u8 *img)
{
	u8 i, a, b, c, d;

	for (i = 0; i < 15; i++) {
		LCD_WINDOW(x, 0x4F, y, 0x9F);
		a = img[i * 4];
		b = img[1 + i * 4];
		c = img[2 + i * 4];
		d = img[3 + i * 4];
		LCD_Put32(a, b, c, d);
		y++;
	}
}

void LCD_Icon63F86(u8 x, u8 y)
{
	u8 i, j, a, b, c;

	for (i = 0; i < 28; i++) {
		LCD_WINDOW(x, 0x4F, y, 0x9F);
		for (j = 0; j < 1; j++) {
			a = g_icon_63F86[i * 3 + j * 3];
			b = g_icon_63F86[i * 3 + j * 3 + 1];
			c = g_icon_63F86[i * 3 + j * 3 + 2];
			LCD_Put24(a, b, c);
		}
		y++;
	}
}

/* 8x7 icon, blank when on != 1. j is never set: the inner loop was removed but its index kept */
void LCD_Icon640CE(u8 x, u8 y, u8 on)
{
	u8 i, j, d;

#ifndef __CC_ARM
	/* j is r8 in the original and never written: r8 is 0 on every path to this function (tasks
	 * start with r8 = 0 and no caller up to the task loops uses r8; checked in the emulator).
	 * GCC would otherwise treat the read as undefined and draw the icon blank. */
	j = 0;
#endif
	for (i = 0; i < 7; i++) {
		LCD_WINDOW(x, 0x4F, y, 0x9F);
		if (on == 1)
			d = g_icon_640CE[i * 1 + j];
		else
			d = 0;
		LCD_Put8(d);
		y++;
	}
}

void LCD_Icon640D5(u8 x, u8 y, u8 on)
{
	u8 i, j, d;

	for (i = 0; i < 7; i++) {
		LCD_WINDOW(x, 0x4F, y, 0x9F);
		for (j = 0; j < 1; j++) {
			if (on == 1)
				d = g_icon_640D5[i + j];
			else
				d = 0;
			LCD_Put8(d);
		}
		y++;
	}
}

void LCD_Put8Inv(u8 b)
{
	LCD_Put3(~(b >> 5) & 7);
	LCD_Put3(~(b >> 2) & 7);
	LCD_Put3(~(b << 1) & 7);
}

/* whole screen: rows alternate data bytes a and b (80 bytes = 240 pixels per row) */
void LCD_Fill(u8 a, u8 b)
{
	u8 i, j;

	LCD_WINDOW(0, 0x4F, 0, 0x9F);
	for (i = 0; i < 80; i++) {
		for (j = 0; j < 80; j++)
			LCD_WriteData(a);
		for (j = 0; j < 80; j++)
			LCD_WriteData(b);
	}
	SoftDelay(1);
}

/* ---- LCD_DrawText (0x2B410) ---- */
extern const u8  g_asciiGlyphIdx[128];
extern const uint16_t g_gbGlyphIdx[];
extern const u8  g_font16x16[][34];
void LCD_Put16(u8 hi, u8 lo);
void LCD_Put16Inv(u8 hi, u8 lo);

/* Text at text column col (< 28) and row (< 9); '\n' starts the next row; bytes >= 0x80 are GB2312
 * pairs drawn from the 16x16 font (2 columns wide, lead bytes 0xA6..0xA8 count as 1). Returns the
 * column after the text. */
u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv)
{
	u8 ascii = 1;
	u8 off = g_lcdColOffset;
	uint16_t idx;
	u8 j, x, y, yEnd;

	if (col >= 28)
		col = 27;
	if (row >= 9)
		row = 8;
	while (*s && col < 28) {
		if (*s == '\n') {
			if (row == 8)
				break;
			s++;
			col = 0;
			row++;
		}
		if ((u8)*s < 0x80)
			ascii = 1;
		else
			ascii = 0;
		if (ascii) {
			idx = g_asciiGlyphIdx[(u8)*s];
			off = g_lcdColOffset;
		} else {
			if (col % 2)
				off = g_lcdColOffset;
			else
				off = g_lcdColOffset;
			if (!s[1])
				break;
			if ((((u8)s[0] >= 0xA1 && (u8)s[0] <= 0xA9) || ((u8)s[0] >= 0xB0 && (u8)s[0] <= 0xF7)) &&
			    (u8)s[1] >= 0xA0) {
				if ((u8)s[0] <= 0xA9)
					idx = g_gbGlyphIdx[((u8)s[0] - 0xA1) * 96 + (u8)s[1] - 0xA0];
				else
					idx = g_gbGlyphIdx[((u8)s[0] - 0xA7) * 96 + (u8)s[1] - 0xA0];
			} else {
				s += 2;
				continue;
			}
		}
		x = col * 3;
		y = row * 17;
		off = x + off;
		yEnd = y + 16;
		for (j = 0; j < 16; j++) {
			LCD_WriteCmd(0x2A);
			LCD_WriteData(off / 240);
			LCD_WriteData(off % 240);
			if (ascii) {
				LCD_WriteData((off + 8) / 240);
				LCD_WriteData((off + 8) % 240);
			} else {
				LCD_WriteData((off + 17) / 240);
				LCD_WriteData((off + 17) % 240);
			}
			LCD_WriteCmd(0x2B);
			LCD_WriteData(0);
			LCD_WriteData(y);
			LCD_WriteData(0);
			LCD_WriteData(yEnd);
			LCD_WriteCmd(0x2C);
			if (ascii) {
				if (inv)
					LCD_Put8Inv(g_font8x16[idx].rows[j]);
				else
					LCD_Put8(g_font8x16[idx].rows[j]);
			} else {
				if (inv)
					LCD_Put16Inv(g_font16x16[idx][j * 2], g_font16x16[idx][1 + j * 2]);
				else
					LCD_Put16(g_font16x16[idx][j * 2], g_font16x16[idx][1 + j * 2]);
			}
			y++;
		}
		if (ascii) {
			s++;
			col++;
		} else {
			if ((u8)*s == 0xA8 || (u8)*s == 0xA7 || (u8)*s == 0xA6)
				col++;
			else
				col += 2;
			s += 2;
		}
	}
	return col;
}

/* 0x2B694 - LCD_DrawText without '\n', inverted where bit (1 << col) of mask is set */
u8 LCD_DrawTextMask(u8 col, u8 row, uint32_t mask, const char *s)
{
	u8 ascii = 1;
	u8 off = g_lcdColOffset;
	uint16_t idx;
	u8 j, x, y, yEnd;

	if (col >= 28)
		col = 27;
	if (row >= 9)
		row = 8;
	while (*s && col < 28) {
		if ((u8)*s < 0x80)
			ascii = 1;
		else
			ascii = 0;
		if (ascii) {
			idx = g_asciiGlyphIdx[(u8)*s];
			off = g_lcdColOffset;
		} else {
			if (col % 2)
				off = g_lcdColOffset;
			else
				off = g_lcdColOffset;
			if (!s[1])
				break;
			if ((((u8)s[0] >= 0xA1 && (u8)s[0] <= 0xA9) || ((u8)s[0] >= 0xB0 && (u8)s[0] <= 0xF7)) &&
			    (u8)s[1] >= 0xA0) {
				if ((u8)s[0] <= 0xA9)
					idx = g_gbGlyphIdx[((u8)s[0] - 0xA1) * 96 + (u8)s[1] - 0xA0];
				else
					idx = g_gbGlyphIdx[((u8)s[0] - 0xA7) * 96 + (u8)s[1] - 0xA0];
			} else {
				s += 2;
				continue;
			}
		}
		x = col * 3;
		y = row * 17;
		off = x + off;
		yEnd = y + 16;
		for (j = 0; j < 16; j++) {
			LCD_WriteCmd(0x2A);
			LCD_WriteData(off / 240);
			LCD_WriteData(off % 240);
			if (ascii) {
				LCD_WriteData((off + 8) / 240);
				LCD_WriteData((off + 8) % 240);
			} else {
				LCD_WriteData((off + 17) / 240);
				LCD_WriteData((off + 17) % 240);
			}
			LCD_WriteCmd(0x2B);
			LCD_WriteData(0);
			LCD_WriteData(y);
			LCD_WriteData(0);
			LCD_WriteData(yEnd);
			LCD_WriteCmd(0x2C);
			if (ascii) {
				if ((1 << col) & mask)
					LCD_Put8Inv(g_font8x16[idx].rows[j]);
				else
					LCD_Put8(g_font8x16[idx].rows[j]);
			} else {
				if ((1 << col) & mask)
					LCD_Put16Inv(g_font16x16[idx][j * 2], g_font16x16[idx][1 + j * 2]);
				else
					LCD_Put16(g_font16x16[idx][j * 2], g_font16x16[idx][1 + j * 2]);
			}
			y++;
		}
		if (ascii) {
			s++;
			col++;
		} else {
			if ((u8)*s == 0xA8 || (u8)*s == 0xA7 || (u8)*s == 0xA6)
				col++;
			else
				col += 2;
			s += 2;
		}
	}
	return col;
}
/* ==== menu helpers (were menu_common.c): same source file as the LCD driver - their frames show
 * armcc knew LCD_DrawText's call tree (see README 'frame not 8-byte aligned') ==== */

typedef struct {
	u8 flags;                /* +0 */
	u8 _1, _2;
	u8 exportLimit;          /* +3 % */
	u8 importLimit;          /* +4 % */
	u8 limitTime;            /* +5 s */
	u8 protectTime;          /* +6 s */
	u8 deviceType;           /* +7 */
} PccCfg_t;
extern PccCfg_t   g_pccCfg;

extern int  NumEdit_Step(u8 col, u8 row, u8 mode, const char *unit);
extern int  NumEdit_StepOption(u8 col, u8 row, u8 mode, const char *options);
extern void Msg_SetOk(void);
extern void Pcc_SaveExportLimit(void);
extern void Pcc_SaveImportLimit(void);
extern void Pcc_SaveLimitTime(void);
extern void Pcc_SaveProtectTime(void);

/* mode 1: centre on the 27-column line, mode 2: right-align, else at col.
 * Width: ASCII 1, GB2312 2 (lead bytes 0xA6..0xA8 are 1 column wide). */
void LCD_DrawTextAligned(u8 mode, u8 col, u8 row, const char *s, u8 inv)
{
	u8 w = 0;
	u8 i = 0;

	while (s[i]) {
		if ((u8)s[i] < 0x80) {
			w++;
			i++;
		} else {
			if (!(s + i)[1])
				break;
			if ((u8)s[i] != 0xA8 && (u8)s[i] != 0xA7 && (u8)s[i] != 0xA6) {
				w += 2;
				i += 2;
			} else {
				w++;
				i += 2;
			}
		}
	}
	if (mode == 1)
		col = (unsigned)(27 - w) >> 1;
	else if (mode == 2)
		col = 26 - w;
	LCD_DrawText(col, row, s, inv);
}

void Pcc_ApplyImportLimit(void)
{
	g_pccCfg.importLimit = g_numEdit.value;
	Pcc_SaveImportLimit();
	Msg_SetOk();
	g_menu[0].ok = g_menu[0].back = Menu_Back;
	g_menu[0].up = g_menu[0].down = Menu_Nop;
}

void Pcc_ApplyLimitTime(void)
{
	g_pccCfg.limitTime = g_numEdit.value;
	Pcc_SaveLimitTime();
	Msg_SetOk();
	g_menu[0].ok = g_menu[0].back = Menu_Back;
	g_menu[0].up = g_menu[0].down = Menu_Nop;
}

void Pcc_ApplyExportLimit(void)
{
	g_pccCfg.exportLimit = g_numEdit.value;
	Pcc_SaveExportLimit();
	Msg_SetOk();
	g_menu[0].ok = g_menu[0].back = Menu_Back;
	g_menu[0].up = g_menu[0].down = Menu_Nop;
}

void Pcc_ApplyProtectTime(void)
{
	g_pccCfg.protectTime = g_numEdit.value;
	Pcc_SaveProtectTime();
	Msg_SetOk();
	g_menu[0].ok = g_menu[0].back = Menu_Back;
	g_menu[0].up = g_menu[0].down = Menu_Nop;
}

void NumEdit_OkOption(void)
{
	if (!NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 2, g_numEdit.options))
		g_numEdit.apply();
}

void NumEdit_UpDownOption(void)
{
	switch (g_key) {
	case KEY_UP: NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 0, g_numEdit.options); break;
	case KEY_DOWN: NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 1, g_numEdit.options); break;
	default: break;
	}
}

void NumEdit_Ok(void)
{
	if (!NumEdit_Step(g_numEdit.col, g_numEdit.row, 2, g_numEdit.unit))
		g_numEdit.apply();
}

void NumEdit_Back(void)
{
	if (!NumEdit_Step(g_numEdit.col, g_numEdit.row, 3, g_numEdit.unit)) {
		NAV_POP();
		g_curScreen();
	}
}

void NumEdit_UpDown(void)
{
	switch (g_key) {
	case KEY_UP: NumEdit_Step(g_numEdit.col, g_numEdit.row, 0, g_numEdit.unit); break;
	case KEY_DOWN: NumEdit_Step(g_numEdit.col, g_numEdit.row, 1, g_numEdit.unit); break;
	default: break;
	}
}

void Menu_Back(void)
{
	NAV_POP();
	g_curScreen();
}

/* number-editor key steps with a fixed unit: (col 10, row 3), 0 = up, 1 = down */
#define NUM_STEP(name, dir, unit) void name(void) { u8 row = 3; NumEdit_Step(10, row, dir, unit); }
NUM_STEP(BatAmps_Down, 1, "A")
NUM_STEP(BatAmps_Up, 0, "A")
NUM_STEP(BatOverVProt_Down, 1, "V")
NUM_STEP(BatOverVProt_Up, 0, "V")
NUM_STEP(BatMaxChargeA_Down, 1, "A")
NUM_STEP(BatMaxChargeA_Up, 0, "A")
NUM_STEP(BatMaxChargeV_Down, 1, "V")
NUM_STEP(BatMaxChargeV_Up, 0, "V")
NUM_STEP(BatMinDischargeV_Down, 1, "V")
NUM_STEP(BatMinDischargeV_Up, 0, "V")
NUM_STEP(BatLowVProt_Down, 1, "V")
NUM_STEP(BatLowVProt_Up, 0, "V")
NUM_STEP(BatEmptyV_Down, 1, "V")
NUM_STEP(BatEmptyV_Up, 0, "V")
NUM_STEP(BatFullV_Down, 1, "V")
NUM_STEP(BatFullV_Up, 0, "V")

/* list line: "n." (n capped at 99, digits from `zero`) then the text, rest of the line blanked */
void Menu_DrawItem(u8 n, u8 zero, u8 sep, u8 row, const char *text, u8 inv)
{
	u8 col = 0;
	char buf[4];

	if (n > 99)
		n = 99;
	buf[0] = buf[1] = buf[2] = buf[3] = 0;
	if (n < 10) {
		buf[0] = n + zero;
		buf[1] = sep;
	} else {
		buf[0] = n / 10 + zero;
		buf[1] = n % 10 + zero;
		buf[2] = sep;
	}
	col = LCD_DrawText(0, row, buf, inv);
	col = LCD_DrawText(col, row, text, inv);
	if (col <= 28)
		LCD_DrawText(col, row, "                          ", inv);
}

void Menu_DrawLine(u8 n, u8 row, const char *text, u8 sel)
{
	Menu_DrawItem(n, '0', '.', row, text, sel);
}


extern const char *g_txtSysInit[];
extern u8 g_language;
extern void LCD_DrawTextAligned(u8 mode, u8 col, u8 row, const char *s, u8 inv);
#ifndef __CC_ARM
extern void CE_DrawBootBanner(void);   /* gcc/port/ce_banner.c: Community Edition name, version, date */
#endif
void Msg_SysInit(void)
{
	u8 row = 3;

	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtSysInit[g_language], 0);
#ifndef __CC_ARM
	CE_DrawBootBanner();
#endif
}



/* 0x25F7C / 0x25F94 */
void BatCapacity_Down(void) { u8 row, col; col = 10; row = 3; NumEdit_Step(col, row, 1, "Ah"); }
void BatCapacity_Up(void) { u8 row, col; col = 10; row = 3; NumEdit_Step(col, row, 0, "Ah"); }
/* 0x26F98 / 0x26FB0 */
void EpsChangeover_Down(void) { u8 row = 3; NumEdit_Step(12, row + 1, 1, "s"); }
void EpsChangeover_Up(void) { u8 row = 3; NumEdit_Step(12, row + 1, 0, "s"); }
/* 0x26B00 - number step on row 2 or 6 */
void NumStep_Row2or6(void)
{
	u8 row = 2;
	if (g_menuSel == 0)
		NumEdit_Step(10, row, 1, "%");
	else
		NumEdit_Step(10, row + 4, 1, "%");
}
/* 0x26B30: clone of NumStep_Row2or6 (tools/clonegen.py) */
void BatDischargeDepth_Up(void)
{
	u8 row = 2;
	if (g_menuSel == 0)
		NumEdit_Step(10, row, 0x0, "%");
	else
		NumEdit_Step(10, row + 4, 0x0, "%");
}

/* 0x26120 - clear the whole screen */
void LCD_Clear(void)
{
	LCD_Fill(0, 0);
}
/* 0x26EF0 - fill pixel row `row` (all 80 columns) with byte v */
void LCD_FillPixelRow(u8 row, u8 v)
{
	u8 i;
	u8 t;
	LCD_WriteCmd(0x2A);
	t = g_lcdColOffset / 240;
	LCD_WriteData(t);
	t = g_lcdColOffset % 240;
	LCD_WriteData(t);
	t = (g_lcdColOffset + 0x4F) / 240;
	LCD_WriteData(t);
	t = (g_lcdColOffset + 0x4F) % 240;
	LCD_WriteData(t);
	LCD_WriteCmd(0x2B);
	LCD_WriteData(0);
	LCD_WriteData(row);
	LCD_WriteData(0);
	LCD_WriteData(0x9F);
	LCD_WriteCmd(0x2C);
	for (i = 0; i < 80; i++)
		LCD_WriteData(v);
	SoftDelay(1);
}
/* 0x57A82: clone of LCD_Clear (tools/clonegen.py) */
void Rtc_WriteReg(u8 a, u8 b);
void Rtc_ClearReg0(void)
{
	Rtc_WriteReg(0, 0);
}
