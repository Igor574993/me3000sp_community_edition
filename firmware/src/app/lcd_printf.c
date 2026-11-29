/* printf to the LCD */
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>

#define u8 uint8_t

extern int LCD_DrawTextMask(u8 col, u8 row, u8 inv, const char *s);

/* 0x28738 - format into a 32-byte buffer and draw it */
int LCD_Printf(u8 col, u8 row, u8 inv, const char *fmt, ...)
{
	va_list ap;
	char buf[32];
	int r;
	va_start(ap, fmt);
	vsprintf(buf, fmt, ap);
	r = LCD_DrawTextMask(col, row, inv, buf);
	va_end(ap);
	return r;
}