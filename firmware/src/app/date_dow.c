/* BCD date helpers: BcdToBin (0x5090A) and the day of the week (0x1B924). DayOfWeek keeps a
 * value in r3 across the BcdToBin call, so both are in one file. */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/util.h"

/* 0x5090A */
uint8_t BcdToBin(uint8_t b)
{
	return (b & 0xF) + (b >> 4) * 10;
}

/* 0x1B924 - day of the week 1..7 from a BCD year, a binary month and a BCD day */
uint8_t Bcd_DayOfWeek(uint8_t yBcd, uint8_t mon, uint8_t dBcd)
{
	uint8_t y;
	uint8_t w;
	y = BcdToBin(yBcd);
	if (y >= 96)
		y -= 96;
	else
		y += 4;
	w = y;
	if ((y & 3) == 0 && mon < 3)
		w += 6;
	w = w + (y >> 2);
	w = w % 7;
	w = w + g_dowMonthOffset[mon];
	w = w + BcdToBin(dBcd);
	w = w + 6;
	w = w % 7;
	w = w + 1;
	return w;
}
