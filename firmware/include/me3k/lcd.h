/* include/me3k/lcd.h - LCD controller and drawing.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. */
#ifndef ME3K_LCD_H
#define ME3K_LCD_H

#include <stdint.h>

/* ---- src/app/lcd.c ---- */
void LCD_BusWrite(uint8_t d);
void LCD_WriteCmd(uint8_t c);
void LCD_WriteData(uint8_t d);
/* 3 pixels -> one data byte, 2 bits per pixel */
void LCD_Put3(uint8_t v);
/* 8 pixels -> 3 data bytes (the last pixel triple has only 2 real pixels) */
void LCD_Put8(uint8_t b);
void LCD_PutChar(uint8_t col, uint8_t row, uint8_t ch);
void LCD_TextCentered(uint8_t row, const char *s);
void LCD_Text(uint8_t col, uint8_t row, const char *s);
void LCD_Put16(uint8_t hi, uint8_t lo);
void LCD_Put16Inv(uint8_t hi, uint8_t lo);
/* 24 pixels from 3 bytes */
void LCD_Put24(uint8_t a, uint8_t b, uint8_t c);
/* 32 pixels from 4 bytes */
void LCD_Put32(uint8_t a, uint8_t b, uint8_t c, uint8_t d);
/* string with the character at index sel drawn inverted (cursor) */
void LCD_TextSel(uint8_t col, uint8_t row, const char *s, uint8_t sel);
/* 24-pixel wide image, 41 rows */
void LCD_Image24(uint8_t x, uint8_t y, const uint8_t *img);
void LCD_Icon63E33(uint8_t x, uint8_t y);
void LCD_Icon6416C(uint8_t x, uint8_t y);
void LCD_Icon640F4(uint8_t x, uint8_t y);
/* 56-pixel solid line, 1 row */
void LCD_Bar56(uint8_t x, uint8_t y);
/* 8x16 bitmap g_glyph16[idx] at text column/row */
void LCD_PutGlyph(uint8_t col, uint8_t row, uint8_t idx);
void LCD_PutCharInv(uint8_t col, uint8_t row, uint8_t ch);
void LCD_PutGlyphInv(uint8_t col, uint8_t row, uint8_t idx);
/* 32-pixel wide image, 15 rows */
void LCD_Image32(uint8_t x, uint8_t y, const uint8_t *img);
void LCD_Icon63F86(uint8_t x, uint8_t y);
/* 8x7 icon, blank when on != 1. */
void LCD_Icon640CE(uint8_t x, uint8_t y, uint8_t on);
void LCD_Icon640D5(uint8_t x, uint8_t y, uint8_t on);
void LCD_Put8Inv(uint8_t b);
/* whole screen: rows alternate data bytes a and b (80 bytes = 240 pixels per row) */
void LCD_Fill(uint8_t a, uint8_t b);
/* Text at text column col (< 28) and row (< 9); '\n' starts the next row; bytes >= 0x80 are GB2312 pairs ... */
uint8_t LCD_DrawText(uint8_t col, uint8_t row, const char *s, uint8_t inv);
/* LCD_DrawText without '\n', inverted where bit (1 << col) of mask is set */
uint8_t LCD_DrawTextMask(uint8_t col, uint8_t row, uint32_t mask, const char *s);
/* mode 1: centre on the 27-column line, mode 2: right-align, else at col. */
void LCD_DrawTextAligned(uint8_t mode, uint8_t col, uint8_t row, const char *s, uint8_t inv);
/* clear the whole screen */
void LCD_Clear(void);
/* fill pixel row `row` (all 80 columns) with byte v */
void LCD_FillPixelRow(uint8_t row, uint8_t v);

/* ---- src/app/lcd_printf.c ---- */
/* format into a 32-byte buffer and draw it */
int LCD_Printf(uint8_t col, uint8_t row, uint8_t inv, const char *fmt, ...);

/* ---- src/app/sys_1d0.c ---- */
/* one text line with a 4-digit number and '%' (glyph 0x25), then next row */
void LCD_PctLine(void);

/* ---- src/app/sys_25x.c ---- */
/* LCD reset pulse on P1.1, controller init, clear */
void LCD_Reset(void);
/* LCD controller init sequence */
void LCD_InitController(void);

/* ---- src/app/tick_timers.c ---- */
/* fill text row `row` (30 columns) with glyph 13 */
void LCD_FillRow13(uint8_t row);

#endif
