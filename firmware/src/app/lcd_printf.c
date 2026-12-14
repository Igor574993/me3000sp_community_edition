/* printf to the LCD */
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include "me3k/lcd.h"

/* 0x28738 - format into a 32-byte buffer and draw it */
int LCD_Printf(uint8_t col, uint8_t row, uint8_t inv, const char *fmt, ...)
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