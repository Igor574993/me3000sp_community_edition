/* include/me3k/lcd.h - LCD controller and drawing.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_LCD_H
#define ME3K_LCD_H

#include <stdint.h>

/* the LCD controller's commands that every drawing function uses; the ones of the initialisation
 * are in src/app/lcd_init.c */
enum {
	LCDCMD_COLUMNS = 0x2A,   /* first and last column (3 pixels each) of the window */
	LCDCMD_ROWS    = 0x2B,   /* first and last pixel row of the window */
	LCDCMD_WRITE   = 0x2C    /* the picture data follows */
};

/* LCD_PutGlyph, LCD_PutGlyphInv: the pictures in g_glyph16. 0..9 are the digits, 0x12..0x2B 'A'..'Z',
 * 0x2C..0x45 'a'..'z'; named here: the ones in use */
enum {
	GLYPH_DOT     = 0x0A,
	GLYPH_MINUS   = 0x0B,
	GLYPH_COLON   = 0x0C,
	GLYPH_BLANK   = 0x0D,
	GLYPH_STAR    = 0x0E,    /* a digit that is not entered yet */
	GLYPH_EXCLAM  = 0x11,
	GLYPH_A       = 0x12,
	GLYPH_D       = 0x15,
	GLYPH_H       = 0x19,
	GLYPH_I       = 0x1A,
	GLYPH_K       = 0x1C,
	GLYPH_O       = 0x20,
	GLYPH_S       = 0x24,
	GLYPH_T       = 0x25,
	GLYPH_V       = 0x27,
	GLYPH_W       = 0x28,
	GLYPH_LOWER_E = 0x30,
	GLYPH_LOWER_H = 0x33,
	GLYPH_LOWER_K = 0x36,
	GLYPH_LOWER_M = 0x38,
	GLYPH_LOWER_S = 0x3E,
	GLYPH_LOWER_T = 0x3F,
	GLYPH_LOWER_Z = 0x45,
	GLYPH_GREATER = 0x47,
	GLYPH_LESS    = 0x48,
	GLYPH_PERCENT = 0x49
};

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
void LCD_IconGrid(uint8_t x, uint8_t y);
void LCD_IconInverter(uint8_t x, uint8_t y);
void LCD_IconLoad(uint8_t x, uint8_t y);
/* 56-pixel solid line, 1 row */
void LCD_Bar56(uint8_t x, uint8_t y);
/* 8x16 bitmap g_glyph16[idx] at text column/row */
void LCD_PutGlyph(uint8_t col, uint8_t row, uint8_t idx);
void LCD_PutCharInv(uint8_t col, uint8_t row, uint8_t ch);
void LCD_PutGlyphInv(uint8_t col, uint8_t row, uint8_t idx);
/* 32-pixel wide image, 15 rows */
void LCD_Image32(uint8_t x, uint8_t y, const uint8_t *img);
void LCD_IconPv(uint8_t x, uint8_t y);
/* 8x7 icon, blank when on != 1. */
void LCD_IconArrowLeft(uint8_t x, uint8_t y, uint8_t on);
void LCD_IconArrowRight(uint8_t x, uint8_t y, uint8_t on);
void LCD_Icon8x7(uint8_t x, uint8_t y, const uint8_t *g);   /* CE: added */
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

/* ---- src/app/irq_priv.c ---- */
/* one text line with a 4-digit number and '%' (glyph 0x25), then next row */
void Info_DrawBattCycles(void);

/* ---- src/app/lcd_init.c ---- */
/* LCD reset pulse on P1.1, controller init, clear */
void LCD_Reset(void);
/* LCD controller init sequence */
void LCD_InitController(void);

/* ---- src/app/tick_timers.c ---- */
/* fill text row `row` (30 columns) with glyph 13 */
void LCD_FillRow13(uint8_t row);

/* g_font8x16: an 8x16 glyph and its character code */
typedef struct { uint8_t rows[16]; uint8_t code; } Glyph8x16_t;

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* uint16_t[]: GB2312 (rows A1..A9, B0..F7) -> index into g_font16x16 */
extern const uint16_t g_gbGlyphIdx[];   /* 0x5A32C */
/* uint8_t[128]: ASCII -> index into g_font8x16 */
extern const uint8_t g_asciiGlyphIdx[128];   /* 0x5DFEC */
/* 16x16 glyphs, 34 bytes each (rows[16][2] + 2) */
extern const uint8_t g_font16x16[][34];   /* 0x5E06C */
extern const Glyph8x16_t g_font8x16[];   /* 0x61856 the 8x16 font */
/* 8x16 bitmaps [n][16]; 8x16 bitmaps [idx * 16 + row] */
extern const uint8_t g_glyph16[];   /* 0x61D73 */
/* 24-px battery level icon */
extern const uint8_t k_batLevelIcon0[];   /* 0x63BCC */
/* 24-px battery level icon */
extern const uint8_t k_batLevelIcon1[];   /* 0x63C47 */
/* 24-px battery level icon */
extern const uint8_t k_batLevelIcon2[];   /* 0x63CC2 */
/* 24-px battery level icon */
extern const uint8_t k_batLevelIcon3[];   /* 0x63D3D */
/* 24-px battery level icon */
extern const uint8_t k_batLevelIcon4[];   /* 0x63DB8 */
/* icon 24x37; 37 rows x 24 px */
extern const uint8_t k_iconGrid[];   /* 0x63E33 home screen: power pylon, 24x37 */
/* icon 24x28; 28 rows x 24 px */
extern const uint8_t k_iconPv[];   /* 0x63F86 home screen: solar panel, 24x28 */
/* 32-px status icon */
extern const uint8_t k_iconWifi[];   /* 0x63FDA status line: the Wi-Fi logo, shown while the Wi-Fi module (UART0) talks, 32x15 */
/* 32-px status icon */
extern const uint8_t k_iconRs485[];   /* 0x64016 status line: RS485 activity, 32x15 */
/* 32-px status icon */
extern const uint8_t k_iconMeter[];   /* 0x64052 status line: external meter on and answering, 32x15 */
/* 32-px status icon (blank) */
extern const uint8_t k_iconBlank[];   /* 0x64092 */
/* icon 8x7; 7 rows x 8 px */
extern const uint8_t k_iconArrowLeft[];   /* 0x640CE home screen: power flow arrow '<', 8x7 */
/* icon 8x7; 7 rows x 8 px */
extern const uint8_t k_iconArrowRight[];   /* 0x640D5 home screen: power flow arrow '>', 8x7 */
/* icon 24x40; 40 rows x 24 px */
extern const uint8_t k_iconLoad[];   /* 0x640F4 home screen: light bulb, 24x40 */
/* icon 48x78; 78 rows x 48 px */
extern const uint8_t k_iconInverter[];   /* 0x6416C home screen: the inverter, 48x78 */
/* LCD panel variant, read from pin P0.6 at start-up: 0 = column offset 0, 1 = column offset 24 and
 * other contrast settings; Modbus register 0x1264; the screen detected at start-up
 * (src/nxp/gpio_init.c) */
extern uint8_t g_lcdPanelType;   /* 0x2007C166 */
/* PF time editor glyphs */
extern uint8_t g_pfTimeGlyphs[4];   /* 0x2007C22C */
/* QV time editor glyphs */
extern uint8_t g_qvTimeGlyphs[];   /* 0x2007C232 */
/* LCD column offset (uint8_t) */
extern uint8_t g_lcdColOffset;   /* 0x2007E150 */
extern uint8_t g_iconBlink;   /* 0x2007E151 */
/* date glyph line of an event record */
extern uint8_t g_dateGlyphs[16];   /* 0x2007F0E8 */

#endif
